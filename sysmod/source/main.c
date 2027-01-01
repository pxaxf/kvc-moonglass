// KvC Moonglass, outside module: records while games, the HOME Menu or other
// apps are in front. The app copies it to the SD card and Luma3DS runs it.
//
// It stays idle (about 0.3 MB) until the button combination is pressed, takes
// its big buffers only while recording, and gives way whenever the console
// needs something: closing the lid, power-off, or the app itself being opened.
//
// Start-up, memory and shutdown follow 3DS Recorder's module
// (github.com/BolgarMaxym97/3ds-recorder, MIT, (C) 2026 BolgarMaxym97).
#include <3ds.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include "hw.h"
#include "mem.h"
#include "mic.h"
#include "recorder.h"
#include "screens.h"
#include "shared_config.h"

#define MB          (1024u * 1024u)
#define KEEP_FREE   (8u * MB)             // the HOME Menu takes about 6 MB when it opens
#define LOW_SPACE   (64ll * 1024 * 1024)
#define BIG_VA      0x0C000000u

Result svcControlMemoryUnsafe(u32 *out, u32 addr, u32 size, MemOp op, MemPerm perm);

// ------------------------------------------------------------------- start-up
#ifndef MOONGLASS_TEST
#define HEAP (256u * 1024u)
extern char *fake_heap_start, *fake_heap_end;
extern u32 __ctru_heap, __ctru_heap_size, __ctru_linear_heap, __ctru_linear_heap_size;
void __sync_init(void);
void __sync_fini(void);
void __system_initSyscalls(void);
void __libc_init_array(void);
void __libc_fini_array(void);

void __system_allocateHeaps(void)
{
	u32 out;
	__ctru_heap = 0x08000000; __ctru_heap_size = HEAP;
	__ctru_linear_heap = 0;   __ctru_linear_heap_size = 0;
	svcControlMemoryUnsafe(&out, __ctru_heap, HEAP, (MemOp)(MEMOP_ALLOC | MEMOP_REGION_SYSTEM),
	                       (MemPerm)(MEMPERM_READ | MEMPERM_WRITE));
	fake_heap_start = (char *)__ctru_heap;
	fake_heap_end = fake_heap_start + HEAP;
}

void __appInit(void)
{
	while (srvInit() == (Result)0xD88007FA) svcSleepThread(500000);
	srvSetBlockingPolicy(true);           // a full service fails instead of blocking for ever
	fsInit();
	archiveMountSdmc();
}

void __appExit(void) { ptmSysmExit(); archiveUnmountAll(); fsExit(); srvExit(); }

void initSystem(void (*ret)(void))
{
	(void)ret;
	__sync_init();
	__system_initSyscalls();
	__system_allocateHeaps();
	__appInit();
	__libc_init_array();
}

void __ctru_exit(int rc)
{
	(void)rc;
	__libc_fini_array();
	__appExit();
	__sync_fini();
	svcExitProcess();
}

static u32 big_top = BIG_VA;
void *big_alloc(u32 size)
{
	u32 out = 0;
	size = (size + 0xFFF) & ~0xFFFu;
	if (osGetMemRegionFree(MEMREGION_SYSTEM) < size + KEEP_FREE) return NULL;
	u32 at = big_top;
	for (u32 left = size; left; ) {       // in pieces: large single requests can be refused
		u32 n = left > 4 * MB ? 4 * MB : left;
		if (R_FAILED(svcControlMemoryUnsafe(&out, big_top, n, (MemOp)(MEMOP_ALLOC | MEMOP_REGION_SYSTEM),
		                                    (MemPerm)(MEMPERM_READ | MEMPERM_WRITE)))) return NULL;
		big_top += n; left -= n;
	}
	return (void *)at;
}
void big_free_all(void)
{
	u32 out;
	if (big_top > BIG_VA) svcControlMemoryUnsafe(&out, BIG_VA, big_top - BIG_VA, MEMOP_FREE, (MemPerm)0);
	big_top = BIG_VA;
}
#endif

// ------------------------------------------------------------------------ log
void mg_log(const char *fmt, ...)
{
	FILE *f = fopen(MG_LOG, "a");
	if (!f) return;
	time_t t = time(NULL);
	struct tm *m = gmtime(&t);
	fprintf(f, "%02d-%02d %02d:%02d:%02d ", m->tm_mon + 1, m->tm_mday, m->tm_hour, m->tm_min, m->tm_sec);
	va_list a;
	va_start(a, fmt);
	vfprintf(f, fmt, a);
	va_end(a);
	fputc('\n', f);
	fclose(f);
}

// ------------------------------------------------------- the notification LED
static u64 led_next, led_keep;
static int led_blinks;
static u8  led_rgb[3];
static bool ptm_ok, shutting_down;

static void led(u8 r, u8 g, u8 b)
{
	if (!ptm_ok || shutting_down) return;
	u32 *c = getThreadCommandBuffer();
	u8 p[100];
	memset(p, 0, 4);
	p[0] = 0x10;
	memset(p + 4, r, 32); memset(p + 36, g, 32); memset(p + 68, b, 32);
	c[0] = IPC_MakeHeader(0x801, 25, 0);   // PTMSYSM:SetInfoLEDPattern
	memcpy(&c[1], p, 100);
	svcSendSyncRequest(*ptmSysmGetSessionHandle());
	led_keep = osGetTime() + 15000;
}

static void blink(int times, u8 r, u8 g, u8 b)
{
	led_blinks = times * 2;
	led_rgb[0] = r; led_rgb[1] = g; led_rgb[2] = b;
	led_next = 0;
}

static void led_step(bool recording)
{
	u64 now = osGetTime();
	if (led_blinks) {
		if (now < led_next) return;
		led_next = now + 250;
		if (led_blinks % 2 == 0) led(led_rgb[0], led_rgb[1], led_rgb[2]); else led(0, 0, 0);
		if (--led_blinks == 0 && recording) led(160, 0, 0);
	} else if (recording && now > led_keep) led(160, 0, 0);   // the system may have used the LED
}

// ------------------------------------------------------------------ recording
static Settings set = { .gain = 40 };
static bool recording, camera;

static void release_all(void)
{
	if (camera) camera_teardown(); else screens_stop();
	recorder_teardown();
	mic_teardown();
	big_free_all();
	recording = false;
}

static void fail(const char *why)
{
	mg_log("not recorded: %s", why);
	blink(3, 200, 0, 0);
}

static void start(void)
{
	struct statvfs v;
	if (statvfs("sdmc:/", &v) == 0 && (s64)v.f_bsize * v.f_bfree < LOW_SPACE * 2) { fail("the SD card is full"); return; }
	if (!hw_new3ds && hw_extended_memory()) { fail("this game leaves too little memory on an Old 3DS"); return; }
	if (hw_module_present(MG_OTHER_TID)) { fail("3DS Recorder is running and uses the mic as well"); return; }

	camera = set.source >= SRC_CAM_BACK;
	const bool both = set.source == SRC_BOTH, app = !both;    // app: a video for the 3DS Camera
	// Old 3DS: pictures are made in the time the game leaves unused on its own core.
	// New 3DS: core 2, which games leave alone.
	RecorderSetup rs = {
		.ring = hw_new3ds ? 3 * MB : 3 * MB / 2, .index = 32000, .jpeg = 224 * 1024, .stack = 0x3000,
		.media_cores = { hw_new3ds ? 2 : 0, 1, -1 }, .media_prio = 0x3F,
		.writer_core = 1, .writer_prio = 0x3E,
		.quality = hw_new3ds ? 80 : 72, .audio_div = 2, .dir = MG_VIDEOS,
	};
	const Mode m = { app ? 480 : 400, both ? 480 : 240, app || hw_new3ds ? 20 : 10, "", app };

	// the selfie camera delivers a mirror image; text should be readable in the video
	const View selfie = { 0, 0, m.w, m.h, 0, 1 };
	camera_view(camera && set.source == SRC_CAM_FRONT ? &selfie : NULL);
	mic_set_gain(set.gain);
	mic_want(set.mic);
	const char *why = NULL;
	if (!mic_setup() || !(camera ? camera_setup() : screens_setup(both)) || !recorder_setup(&rs)) why = "not enough free memory";
	else {
		frame_acquire = camera ? camera_acquire : screens_acquire;
		frame_release = camera ? camera_release : screens_release;
		if (!mic_start()) why = "the mic did not start";
		else if (!(camera ? camera_start(set.source == SRC_CAM_FRONT, m.w, m.h, m.fps) : screens_start(both, m.fps)))
			why = "no pictures";
	}
	if (why) { release_all(); fail(why); return; }
	recorder_set_gain(set.gain);
	recorder_start(&m);
	recording = true;
	led_blinks = 0;
	led(160, 0, 0);
	mg_log("recording, source %d, gain %d, %lu KB of system memory left", set.source, set.gain,
	       (unsigned long)(osGetMemRegionFree(MEMREGION_SYSTEM) / 1024));
}

static void stop(const char *why)
{
	if (!recording) return;
	int s = recorder_seconds(), rep = recorder_repeated_pct();
	Result cam = camera ? camera_error() : 0;
	recorder_stop();
	while (recorder_active() || recorder_saving()) { mic_step(); svcSleepThread(5000000); }
	bool bad = recorder_error() != REC_OK || !recorder_bytes_per_sec();
	mg_log("stopped (%s): %d s, %d%% repeated pictures, %s%s%08lX, %s", why, s, rep,
	       recorder_error() == REC_OK ? "saved" : "SD CARD ERROR", ", camera ", (unsigned long)cam, recorder_path());
	release_all();
	if (bad && s > 3) blink(3, 200, 0, 0); else blink(2, 0, 160, 60);
}

// ------------------------------------------------------------------ main loop
int main(void)
{
#ifdef MOONGLASS_TEST
	extern void test_init(void);
	test_init();
#endif
	hw_init();
	ptm_ok = R_SUCCEEDED(ptmSysmInit());
	mkdir("sdmc:/3ds", 0777);
	mkdir(MG_DIR, 0777);
	struct stat st;
	if (stat(MG_LOG, &st) == 0 && st.st_size > 65536) remove(MG_LOG);
	settings_load(&set);
	mg_log("outside mode " MG_VERSION " started, %s 3DS, hotkey %d", hw_new3ds ? "New" : "Old", set.hotkey);

	Handle notes = 0;
	if (R_SUCCEEDED(srvEnableNotification(&notes))) {
		static const u16 ids[] = { 0x100, 0x108, 0x10C, 0x214 };   // end, power-off, program starts, lid closed
		for (unsigned i = 0; i < sizeof ids / sizeof *ids; i++) srvSubscribe(ids[i]);
	}
	blink(1, 90, 170, 220);

	bool held = true, app_open = true;        // the app that started us is in front
	u64 next_app = 0, next_space = 0;
	for (;;) {
		u32 note = 0;
		if (notes && svcWaitSynchronization(notes, 0) == 0 && R_FAILED(srvReceiveNotification(&note))) note = 0;
		if (note == 0x100 || note == 0x108) {
			shutting_down = true;
			stop("the console turns off or restarts");
			if (note == 0x100) break;
		}
		if (note == 0x214) stop("lid closed");
		if (note == 0x10C) { next_app = 0; if (recording && !camera) screens_hold(2500); }

		u64 now = osGetTime();
		if (now >= next_app && !shutting_down) {
			next_app = now + 1000;
			bool open = hw_app_tid() == MG_APP_TID;
			if (open && recording) stop("the Moonglass app was opened");   // it needs mic and camera
			if (!open && app_open) settings_load(&set);
			app_open = open;
		}
		if (recording && now >= next_space) {
			next_space = now + 5000;
			struct statvfs v;
			if (statvfs("sdmc:/", &v) == 0 && (s64)v.f_bsize * v.f_bfree < LOW_SPACE) stop("the SD card is full");
			else if (recorder_error() != REC_OK) stop("the SD card did not take the data");
		}

		u32 mask = hotkey_mask(set.hotkey);
		bool down = (hw_pad() & mask) == mask;
		if (down && !held && !app_open && !shutting_down) { if (recording) stop("button"); else start(); }
		held = down;

		if (recording) mic_step();
		led_step(recording);
		svcSleepThread(recording ? 20000000 : 50000000);
	}
	return 0;
}
