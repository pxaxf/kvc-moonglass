// Two threads besides the camera's:
//   media  - reads the mic, runs the meter, encodes JPEG, builds AVI chunks
//   writer - moves finished bytes from a RAM ring to the SD card
// The ring absorbs the pauses that SD cards make, so sound is never cut.
//
// The mic clock and the system tick come from the same crystal (one sample
// every 8192 ticks). Video frames are placed by system tick, so picture and
// sound cannot drift apart however long the clip gets.
#include "recorder.h"
#include "adpcm.h"
#include "avi.h"
#include "camera.h"
#include "dcim.h"
#include "jpeg.h"
#include "mem.h"
#include "mic.h"
#include <fcntl.h>
#include <malloc.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#define TICKS_PER_SAMPLE (8192 * cfg.audio_div)
#ifndef MAX_FILE
#define MAX_FILE         1900000000u      // many players stop at 2 GB
#endif
#define AUDIO_RESERVE    (ring_cap / 16)  // ring space video may not use
#define PCM_CAP          16384
#define PCM_CHUNK        3273             // 0.1 s
#ifndef CAMERA_APP_SECS
#define CAMERA_APP_SECS  598              // the 3DS Camera takes videos up to 10 minutes
#endif
#define WRITE_MIN        (64 * 1024)
#define WRITE_MAX        (256 * 1024)

static RecorderSetup cfg;
Frame *(*frame_acquire)(u32) = camera_acquire;
void   (*frame_release)(Frame *) = camera_release;

// ------------------------------------------------------------- ring + writer
typedef enum { CMD_OPEN, CMD_CLOSE } CmdType;
typedef struct { u64 pos; CmdType type; char path[80]; u8 *header; } Cmd;
#define NCMD 8

static u8        *ring;
static u32        ring_cap;
static u64        ring_w, ring_r;
static Cmd        cmds[NCMD];
static u32        cmd_w, cmd_r;
static LightLock  ring_lock;
static LightEvent ring_wake;
static volatile bool writer_quit, write_failed;
static Thread     writer, media;

static u32 ring_free(void)
{
	LightLock_Lock(&ring_lock);
	u32 n = ring_cap - (u32)(ring_w - ring_r);
	LightLock_Unlock(&ring_lock);
	return n;
}

static void ring_put(const void *src, u32 n)       // caller checked ring_free()
{
	const u8 *s = src;
	u32 at = (u32)(ring_w % ring_cap), first = ring_cap - at;
	if (first > n) first = n;
	memcpy(ring + at, s, first);
	memcpy(ring, s + first, n - first);
	LightLock_Lock(&ring_lock);
	ring_w += n;
	bool wake = ring_w - ring_r >= WRITE_MIN;
	LightLock_Unlock(&ring_lock);
	if (wake) LightEvent_Signal(&ring_wake);
}

static void ring_put_wait(const void *src, u32 n)  // for data that must not be lost
{
	const u8 *s = src;
	while (n) {
		u32 k = ring_free();
		if (k > n) k = n;
		if (k > WRITE_MAX) k = WRITE_MAX;
		if (!k) { LightEvent_Signal(&ring_wake); svcSleepThread(2000000); continue; }
		ring_put(s, k);
		s += k; n -= k;
	}
}

static void ring_cmd(CmdType type, const char *path, u8 *header)
{
	for (;;) {
		LightLock_Lock(&ring_lock);
		if (cmd_w - cmd_r < NCMD) break;
		LightLock_Unlock(&ring_lock);
		svcSleepThread(2000000);
	}
	Cmd *c = &cmds[cmd_w % NCMD];
	c->pos = ring_w; c->type = type; c->header = header;
	snprintf(c->path, sizeof c->path, "%s", path ? path : "");
	cmd_w++;
	LightLock_Unlock(&ring_lock);
	LightEvent_Signal(&ring_wake);
}

static bool write_all(int fd, const u8 *p, u32 n)
{
	while (n) {
		ssize_t k = write(fd, p, n);
		if (k <= 0) return false;
		p += k; n -= (u32)k;
	}
	return true;
}

static void writer_thread(void *arg)
{
	(void)arg;
	int fd = -1;
	for (;;) {
		LightLock_Lock(&ring_lock);
		u64 avail = ring_w - ring_r;
		u32 at = (u32)(ring_r % ring_cap);
		bool have_cmd = cmd_r != cmd_w;
		Cmd c;
		if (have_cmd) {
			c = cmds[cmd_r % NCMD];
			avail = c.pos - ring_r;
		}
		LightLock_Unlock(&ring_lock);

		if (have_cmd && avail == 0) {
			if (c.type == CMD_OPEN) {
				fd = open(c.path, O_WRONLY | O_CREAT | O_TRUNC, 0666);
				if (fd < 0) write_failed = true;
			} else {
				if (fd >= 0) {
					if (lseek(fd, 0, SEEK_SET) != 0 || !write_all(fd, c.header, AVI_HEADER_SIZE))
						write_failed = true;
					if (close(fd) != 0) write_failed = true;
				}
				fd = -1;
				free(c.header);
			}
			LightLock_Lock(&ring_lock);
			cmd_r++;
			LightLock_Unlock(&ring_lock);
			continue;
		}
		if (avail >= WRITE_MIN || (have_cmd && avail)) {
			u32 n = avail > WRITE_MAX ? WRITE_MAX : (u32)avail;
			if (n > ring_cap - at) n = ring_cap - at;
			if (fd >= 0 && !write_failed && !write_all(fd, ring + at, n)) write_failed = true;
			LightLock_Lock(&ring_lock);
			ring_r += n;                           // after a failure data is dropped
			LightLock_Unlock(&ring_lock);
			continue;
		}
		if (writer_quit) break;
		LightEvent_WaitTimeout(&ring_wake, 100000000LL);
	}
	if (fd >= 0) close(fd);
}

// -------------------------------------------------------------- media thread
static struct {
	bool open;
	AviInfo info;
	u64 t0;
	u64 heard;                            // samples taken from the mic, before any conversion
	u32 last_jpeg;                        // size of the picture still in jpeg_buf
	int part;
	Adpcm adpcm;
	Resampler rs;
} seg;

static Mode           mode;
static AviIndexEntry *index_buf;
static u8            *jpeg_buf;
static s16            pcm[PCM_CAP];
static int            pcm_n;
static char           base_path[64], cur_path[80];
static volatile bool  want_rec, active, media_quit;
static volatile u64   clip_t0;
static volatile u32   clip_bytes, clip_frames, clip_repeated, last_rate;
static volatile int   gain = 40;
static volatile bool  auto_request;
static AutoGain       agc;
static Level          level;
static LightLock      level_lock;
static u64            level_mute;          // the meter shows nothing until then

static bool put_chunk(u32 id, const void *data, u32 n, u32 reserve)
{
	u32 total = 8 + n + (n & 1);
	if (ring_free() < total + reserve) return false;
	u8 h[8];
	const u8 zero = 0;
	avi_chunk_header(h, id, n);
	ring_put(h, 8);
	if (n) ring_put(data, n);
	if (n & 1) ring_put(&zero, 1);
	index_buf[seg.info.index_entries++] = (AviIndexEntry){ id, 0x10, seg.info.movi_bytes + 4, n };
	seg.info.movi_bytes += total;
	clip_bytes += total;
	if (id == AVI_CK_VIDEO) {
		seg.info.frames++; clip_frames++;
		if (!n) clip_repeated++;
		if (n > seg.info.max_video) seg.info.max_video = n;
	} else {
		seg.info.samples += seg.info.block ? (u32)seg.info.block_samples : n / 2;
		if (n > seg.info.max_audio) seg.info.max_audio = n;
	}
	return true;
}

static void flush_blocks(void)            // whole ADPCM blocks only
{
	u8 out[ADPCM_BLOCK];
	int done = 0;
	while (pcm_n - done >= ADPCM_SAMPLES) {
		Adpcm before = seg.adpcm;
		adpcm_block(&seg.adpcm, pcm + done, out);
		if (!put_chunk(AVI_CK_AUDIO, out, sizeof out, 0)) { seg.adpcm = before; break; }
		done += ADPCM_SAMPLES;
	}
	pcm_n -= done;
	memmove(pcm, pcm + done, pcm_n * 2);
}

static void flush_pcm(void)
{
	if (mode.camera_app) { flush_blocks(); return; }
	if (pcm_n && put_chunk(AVI_CK_AUDIO, pcm, pcm_n * 2, 0)) pcm_n = 0;
}

static void open_segment(u64 t0)
{
	u8 *hdr = malloc(AVI_HEADER_SIZE);
	memset(&seg.info, 0, sizeof seg.info);
	seg.info.width = mode.w; seg.info.height = mode.h; seg.info.fps = mode.fps;
	seg.info.rate = AVI_AUDIO_RATE / cfg.audio_div;
	seg.info.stamp = stamp_now();
	jpeg_set_stamp(&seg.info.stamp);
	seg.heard = 0;
	seg.last_jpeg = 0;
	if (mode.camera_app) {
		seg.info.rate = ADPCM_RATE;
		seg.info.block = ADPCM_BLOCK;
		seg.info.block_samples = ADPCM_SAMPLES;
		memset(&seg.adpcm, 0, sizeof seg.adpcm);
		if (!seg.part) resample_init(&seg.rs, cfg.audio_div);
	}
	seg.t0 = t0;
	seg.part++;
	if (mode.camera_app && dcim_next(cur_path, sizeof cur_path, "AVI")) { }
	else if (seg.part == 1) snprintf(cur_path, sizeof cur_path, "%s.avi", base_path);
	else               snprintf(cur_path, sizeof cur_path, "%s_%d.avi", base_path, seg.part);
	ring_cmd(CMD_OPEN, cur_path, NULL);
	if (hdr) {
		avi_build_header(hdr, &seg.info);
		ring_put_wait(hdr, AVI_HEADER_SIZE);
		free(hdr);
	} else write_failed = true;
	seg.open = true;
}

static void close_segment(void)
{
	if (!seg.open) return;
	if (mode.camera_app && pcm_n) {       // fill the last block
		int want = (pcm_n + ADPCM_SAMPLES - 1) / ADPCM_SAMPLES * ADPCM_SAMPLES;
		if (want <= PCM_CAP) { memset(pcm + pcm_n, 0, (want - pcm_n) * 2); pcm_n = want; }
	}
	flush_pcm();
	pcm_n = 0;
	u32 bytes = seg.info.index_entries * 16;
	u8 h[8];
	avi_chunk_header(h, AVI_CK_INDEX, bytes);
	ring_put_wait(h, 8);
	ring_put_wait(index_buf, bytes);
	u8 *hdr = malloc(AVI_HEADER_SIZE);
	if (hdr) {
		avi_build_header(hdr, &seg.info);
		ring_cmd(CMD_CLOSE, NULL, hdr);
	} else write_failed = true;
	seg.open = false;
}

static void feed_audio(const s16 *s, int n)
{
	while (n > 0) {
		int room = PCM_CAP - pcm_n, k = n;
		if (mode.camera_app) {
			if (room < 1100) return;          // ring is full; keep_audio_time() fills the gap later
			if (k > 1024) k = 1024;
			pcm_n += resample(&seg.rs, s, k, pcm + pcm_n);
			if (pcm_n >= ADPCM_SAMPLES) flush_pcm();
		} else {
			if (!room) return;
			if (k > room) k = room;
			memcpy(pcm + pcm_n, s, k * 2);
			pcm_n += k;
			if (pcm_n >= PCM_CHUNK) flush_pcm();
		}
		seg.heard += k; s += k; n -= k;
	}
}

// If samples went missing (mic restarted, card stalled), fill with silence so
// that sound stays in step with the picture.
static void keep_audio_time(void)
{
	static const s16 silence[2048];
	const s64 hz = AVI_AUDIO_RATE / cfg.audio_div;
	s64 due = (s64)((svcGetSystemTick() - seg.t0) / TICKS_PER_SAMPLE);
	if (due - (s64)seg.heard <= hz / 2) return;
	while (due - (s64)seg.heard > hz / 16) {
		u64 before = seg.heard;
		feed_audio(silence, 2048);
		if (seg.heard == before) break;
	}
}

// AVI players take an empty chunk for "same picture again". Whether the 3DS
// Camera does is not known, so its videos get the picture itself once more.
static bool repeat_picture(void)
{
	if (mode.camera_app && seg.last_jpeg) {
		if (!put_chunk(AVI_CK_VIDEO, jpeg_buf, seg.last_jpeg, AUDIO_RESERVE)) return false;
		clip_repeated++;
		return true;
	}
	return put_chunk(AVI_CK_VIDEO, NULL, 0, 0);
}

static void video_frame(Frame *f)
{
	if (!seg.open) {
		mic_discard();
		pcm_n = 0;
		clip_t0 = f->tick;
		open_segment(f->tick);
	} else if (seg.info.movi_bytes > MAX_FILE || seg.info.index_entries > cfg.index - 64 ||
	           (mode.camera_app && seg.info.frames >= (u32)(CAMERA_APP_SECS * mode.fps))) {
		close_segment();
		open_segment(f->tick);
	}
	if (f->tick < seg.t0) return;
	u32 slot = (u32)((f->tick - seg.t0) * mode.fps / SYSCLOCK_ARM11);
	if (slot < seg.info.frames) return;                  // early: this slot is filled
	while (seg.info.frames < slot && seg.info.index_entries < cfg.index - 8)
		if (!repeat_picture()) return;
	u32 n = f->encode(f, jpeg_buf, cfg.jpeg);
	seg.last_jpeg = n;
	if (!n || !put_chunk(AVI_CK_VIDEO, jpeg_buf, n, AUDIO_RESERVE)) repeat_picture();
}

static void media_thread(void *arg)
{
	(void)arg;
	static s16 in[8192];
	u32 seen = 0;
	while (!media_quit) {
		LightEvent_WaitTimeout(&camera_frame_event, 20000000LL);

		int n;
		while ((n = mic_read(in, 8192)) > 0) {
			LightLock_Lock(&level_lock);
			if (osGetTime() < level_mute) level = (Level){ 0 };
			else level_feed(&level, in, n);
			LightLock_Unlock(&level_lock);
			if (auto_request) { auto_request = false; autogain_start(&agc); }
			int g = autogain_step(&agc, in, n, gain);
			if (g != gain) { gain = g; mic_set_gain(g); }
			if (seg.open) feed_audio(in, n);
			if (n < 8192) break;
		}
		if (seg.open) keep_audio_time();

		if (want_rec && !write_failed) {
			Frame *f = frame_acquire(seen);
			if (f) {
				seen = f->seq;
				video_frame(f);
				frame_release(f);
			}
			u64 ms = (svcGetSystemTick() - clip_t0) / (SYSCLOCK_ARM11 / 1000);
			if (seg.open && ms > 2000) last_rate = (u32)((u64)clip_bytes * 1000 / ms);
		} else if (active) {
			close_segment();
			want_rec = false;
			active = false;
		}
	}
	close_segment();
	active = false;
}

// ---------------------------------------------------------------- public API
static Thread spawn(ThreadFunc fn, int prio, const int *cores, int n)
{
	for (int i = 0; i < n; i++) {
		Thread t = cores[i] < 0 ? NULL : threadCreate(fn, NULL, cfg.stack, prio, cores[i], false);
		if (t) return t;
	}
	return NULL;
}

bool recorder_setup(const RecorderSetup *s)
{
	static bool locks;
	cfg = *s;
	if (!locks) { LightLock_Init(&ring_lock); LightLock_Init(&level_lock); locks = true; }
	LightEvent_Init(&ring_wake, RESET_ONESHOT);
	ring_w = ring_r = 0;
	cmd_w = cmd_r = 0;
	media_quit = writer_quit = want_rec = active = write_failed = false;
	seg.open = false;
	pcm_n = 0;
	ring_cap = cfg.ring;
	ring = big_alloc(ring_cap);
	index_buf = big_alloc(cfg.index * sizeof *index_buf);
	jpeg_buf = big_alloc(cfg.jpeg);
	if (!ring || !index_buf || !jpeg_buf) return false;
	jpeg_init(cfg.quality);
	writer = spawn(writer_thread, cfg.writer_prio, &cfg.writer_core, 1);
	media  = spawn(media_thread, cfg.media_prio, cfg.media_cores, 3);
	return writer && media;
}

void recorder_teardown(void)
{
	want_rec = false;
	media_quit = true;
	if (media) { threadJoin(media, U64_MAX); threadFree(media); media = NULL; }
	writer_quit = true;
	LightEvent_Signal(&ring_wake);
	if (writer) { threadJoin(writer, U64_MAX); threadFree(writer); writer = NULL; }
	big_free(ring); big_free(index_buf); big_free(jpeg_buf);
	ring = NULL; index_buf = NULL; jpeg_buf = NULL;
}

bool recorder_start(const Mode *m)
{
	if (active || recorder_saving()) return false;
	mkdir(cfg.dir, 0777);
	time_t now = time(NULL);
	struct tm *t = localtime(&now);
	snprintf(base_path, sizeof base_path, "%s/%04d-%02d-%02d_%02d-%02d-%02d", cfg.dir,
	         t->tm_year + 1900, t->tm_mon + 1, t->tm_mday, t->tm_hour, t->tm_min, t->tm_sec);
	mode = *m;
	seg.part = 0;
	clip_bytes = clip_frames = clip_repeated = 0;
	clip_t0 = svcGetSystemTick();
	write_failed = false;
	active = true;
	__dmb();
	want_rec = true;
	return true;
}

void recorder_stop(void) { want_rec = false; }
bool recorder_active(void) { return active; }

bool recorder_saving(void)
{
	LightLock_Lock(&ring_lock);
	bool busy = !active && cmd_r != cmd_w;
	LightLock_Unlock(&ring_lock);
	return busy;
}

int recorder_seconds(void)
{
	return active ? (int)((svcGetSystemTick() - clip_t0) / SYSCLOCK_ARM11) : 0;
}

int recorder_repeated_pct(void)
{
	u32 n = clip_frames;
	return n ? (int)(clip_repeated * 100 / n) : 0;
}

u32         recorder_bytes_per_sec(void) { return last_rate; }
RecError    recorder_error(void) { return write_failed ? REC_WRITE_ERROR : REC_OK; }
const char *recorder_path(void) { return cur_path; }

void recorder_mute_level(int ms)
{
	LightLock_Lock(&level_lock);
	level_mute = osGetTime() + ms;
	level = (Level){ 0 };
	LightLock_Unlock(&level_lock);
}

Level recorder_level(void)
{
	LightLock_Lock(&level_lock);
	Level l = level;
	LightLock_Unlock(&level_lock);
	return l;
}

int  recorder_gain(void) { return gain; }
void recorder_set_gain(int g)
{
	if (g < 0) g = 0;
	if (g > MIC_GAIN_MAX) g = MIC_GAIN_MAX;
	agc.active = 0;
	gain = g;
	mic_set_gain(g);
}
void recorder_autogain(void) { auto_request = true; }
bool recorder_autogain_active(void) { return auto_request || agc.active; }
