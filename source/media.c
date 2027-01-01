#include "media.h"
#include "mpo.h"
#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>

#define MINIMP3_IMPLEMENTATION
#define MINIMP3_NO_SIMD
#define MINIMP3_ONLY_MP3
#include "minimp3.h"

#define PIECE     8192                     // bytes of sound read at once
#define OUT_MAX   (PIECE * 2 + 64)         // values that a piece can hold (4 bits each)
#define FILE_MAX  (16u * 1024 * 1024)      // largest picture
#define MP3_IN    16384

typedef struct { uint32_t off, size; } Pic;
typedef struct { uint32_t off, size, start; } Snd;
enum { PCM8, PCM16, IMA, MP3 };

struct Media {
	MediaKind kind;
	int       fd;
	uint32_t  length;
	// pictures
	double    fps;
	Pic      *pic;   int npic, cap_pic;
	uint8_t  *buf;   uint32_t cap_buf;
	// sound
	int       fmt, rate, ch, align;
	Snd      *snd;   int nsnd, cap_snd;
	uint32_t  samples;                      // in all pieces
	int       next;                         // piece to read next
	int16_t  *out;   int out_n, out_at;     // decoded, per channel
	uint8_t  *in;
	// MP3
	mp3dec_t *mp3;
	uint32_t  body, at;
	int       in_n, in_at, kbps;
	Stamp     stamp; bool dated;
	uint16_t *tmp;   int tmp_n;             // a picture before it is scaled
	uint32_t  loaded;                       // bytes of the picture in buf
};

static uint32_t r32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }
static uint32_t r16(const uint8_t *p) { return p[0] | p[1] << 8; }

static uint32_t rd(int fd, uint32_t at, void *p, uint32_t n)     // returns the bytes read
{
	uint32_t got = 0;
	if (lseek(fd, (off_t)at, SEEK_SET) != (off_t)at) return 0;
	while (got < n) {
		ssize_t k = read(fd, (uint8_t *)p + got, n - got);
		if (k <= 0) break;
		got += (uint32_t)k;
	}
	return got;
}

static bool grow(void **p, int *cap, int n, size_t each)
{
	if (n < *cap) return true;
	int c = *cap ? *cap * 2 : 1024;
	void *q = realloc(*p, c * each);
	if (!q) return false;
	*p = q; *cap = c;
	return true;
}

bool media_kind(const char *name, MediaKind *k)
{
	const char *e = strrchr(name, '.');
	if (!e || name[0] == '.') return false;
	if (!strcasecmp(e, ".avi")) *k = M_VIDEO;
	else if (!strcasecmp(e, ".jpg") || !strcasecmp(e, ".jpeg") || !strcasecmp(e, ".mpo")) *k = M_PICTURE;
	else if (!strcasecmp(e, ".wav") || !strcasecmp(e, ".mp3")) *k = M_AUDIO;
	else return false;
	return true;
}

// ---------------------------------------------------------------- sound setup
static uint32_t samples_in(const Media *m, uint32_t bytes)
{
	if (m->fmt == PCM8)  return bytes / m->ch;
	if (m->fmt == PCM16) return bytes / (2 * m->ch);
	uint32_t full = bytes / m->align, rest = bytes % m->align, head = 4 * m->ch;
	return full * ((m->align - head) * 2 / m->ch + 1) + (rest > head ? (rest - head) * 2 / m->ch + 1 : 0);
}

static bool sound_format(Media *m, const uint8_t *f, uint32_t n)
{
	if (n < 16) return false;
	int tag = r16(f), ch = r16(f + 2), bits = r16(f + 14);
	uint32_t rate = r32(f + 4);
	m->align = r16(f + 12);
	if (tag == 0xFFFE && n >= 26) tag = r16(f + 24);
	if (ch < 1 || ch > 2 || rate < 4000 || rate > 96000) return false;
	if (tag == 1 && bits == 8) m->fmt = PCM8;
	else if (tag == 1 && bits == 16) m->fmt = PCM16;
	else if (tag == 0x11 && bits == 4) m->fmt = IMA;
	else return false;
	if (m->fmt == IMA ? (m->align <= 4 * ch || m->align > PIECE || m->align % (4 * ch)) : false) return false;
	if (m->fmt != IMA) m->align = ch * (m->fmt == PCM16 ? 2 : 1);
	m->rate = (int)rate; m->ch = ch;
	return true;
}

static bool add_sound(Media *m, uint32_t off, uint32_t size)
{
	const uint32_t most = PIECE / m->align * m->align;
	while (size) {
		uint32_t n = size < most ? size : most;
		if (!grow((void **)&m->snd, &m->cap_snd, m->nsnd, sizeof *m->snd)) return false;
		m->snd[m->nsnd++] = (Snd){ off, n, m->samples };
		m->samples += samples_in(m, n);
		off += n; size -= n;
	}
	return true;
}

static bool sound_buffers(Media *m)
{
	m->in = malloc(m->fmt == MP3 ? MP3_IN : PIECE);
	m->out = malloc((OUT_MAX > MINIMP3_MAX_SAMPLES_PER_FRAME ? OUT_MAX : MINIMP3_MAX_SAMPLES_PER_FRAME) * sizeof *m->out);
	return m->in && m->out;
}

// ------------------------------------------------------------------- opening
static const char *open_avi(Media *m)
{
	static const char *const bad = "This video cannot be read.";
	const char *why = bad;
	enum { HEAD = 65536 };
	uint8_t *h = malloc(HEAD), *idx = NULL;
	if (!h) return "Not enough memory.";
	uint32_t n = rd(m->fd, 0, h, HEAD), at = 12, movi = 0, movi_n = 0;
	int stream = -1, video = -1, sound = -1;
	if (n < 64 || memcmp(h, "RIFF", 4) || memcmp(h + 8, "AVI ", 4)) goto out;
	bool vids = false, auds = false;
	while (at + 12 <= n) {
		const uint8_t *c = h + at, *b = c + 8;
		uint32_t size = r32(c + 4);
		if (!memcmp(c, "LIST", 4)) {
			if (!memcmp(b, "movi", 4)) { movi = at + 8; movi_n = size; break; }
			if (!memcmp(b, "strl", 4)) { stream++; vids = auds = false; }
			if (!memcmp(b, "hdrl", 4) || !memcmp(b, "strl", 4)) { at += 12; continue; }      // look inside
		}
		if (size > m->length || (at + 8 + size > n && memcmp(c, "JUNK", 4))) goto out;
		if (!memcmp(c, "strh", 4) && size >= 28) {
			vids = !memcmp(b, "vids", 4) && video < 0;
			auds = !memcmp(b, "auds", 4) && sound < 0;
			if (vids && r32(b + 20)) { m->fps = (double)r32(b + 24) / r32(b + 20); }
		} else if (!memcmp(c, "strf", 4)) {
			if (vids && size >= 20) {
				if (strncasecmp((const char *)b + 16, "MJPG", 4)) { why = "This kind of video is not supported."; goto out; }
				video = stream;
			}
			if (auds && sound_format(m, b, size)) sound = stream;
		}
		if (at + 8 + size + (size & 1) > n) {                  // a very long JUNK
			at += 8 + size + (size & 1);
			uint8_t t[12];
			if (rd(m->fd, at, t, 12) == 12 && !memcmp(t, "LIST", 4) && !memcmp(t + 8, "movi", 4)) { movi = at + 8; movi_n = r32(t + 4); }
			break;
		}
		at += 8 + size + (size & 1);
	}
	if (!movi || video < 0 || m->fps < .5 || m->fps > 120) goto out;
	why = "This video was not finished when it was recorded.";
	uint8_t t[8];
	at = movi + movi_n + (movi_n & 1);
	if (movi_n < 12 || at < movi || rd(m->fd, at, t, 8) != 8 || memcmp(t, "idx1", 4)) goto out;
	n = r32(t + 4) & ~15u;
	if (n < 16 || n > m->length || n > (8u << 20)) goto out;
	why = "Not enough memory.";
	if (!(idx = malloc(n))) goto out;
	n = rd(m->fd, at + 8, idx, n) & ~15u;
	uint32_t base = n && r32(idx + 8) >= movi ? 0 : movi;     // some programs count from the start of the file
	for (uint32_t i = 0; i < n; i += 16) {
		const uint8_t *e = idx + i;
		int s = (e[0] - '0') * 10 + e[1] - '0';
		uint32_t off = base + r32(e + 8) + 8, size = r32(e + 12);
		if (off < 8 || off > m->length || size > m->length - off) continue;
		if (s == video && e[2] == 'd') {
			if (!grow((void **)&m->pic, &m->cap_pic, m->npic, sizeof *m->pic)) goto out;
			m->pic[m->npic++] = (Pic){ off, size };
		} else if (s == sound && e[2] == 'w' && !add_sound(m, off, size)) goto out;
	}
	why = m->npic ? NULL : bad;
	if (!m->nsnd) m->rate = 0;
	if (!why && m->rate && !sound_buffers(m)) why = "Not enough memory.";
out:
	free(h); free(idx);
	return why;
}

static const char *open_wav(Media *m)
{
	uint8_t h[64];
	uint32_t at = 12;
	if (rd(m->fd, 0, h, 12) != 12 || memcmp(h, "RIFF", 4) || memcmp(h + 8, "WAVE", 4)) return "This sound file cannot be read.";
	while (at < m->length && rd(m->fd, at, h, 8) == 8) {
		uint32_t size = r32(h + 4);
		if (!memcmp(h, "fmt ", 4)) {
			uint8_t f[40];
			if (!sound_format(m, f, rd(m->fd, at + 8, f, size < sizeof f ? size : sizeof f))) return "This kind of WAV is not supported.";
		} else if (!memcmp(h, "data", 4)) {
			if (!m->rate) break;
			if (size > m->length - at - 8) size = m->length - at - 8;
			if (!add_sound(m, at + 8, size) || !sound_buffers(m)) return "Not enough memory.";
			return m->samples ? NULL : "This sound file is empty.";
		}
		if (size > m->length) break;
		at += 8 + size + (size & 1);
	}
	return "This sound file cannot be read.";
}

static bool mp3_more(Media *m)              // decodes one frame into out
{
	for (;;) {
		if (m->in_n - m->in_at < MP3_IN / 2 && m->at < m->length) {
			memmove(m->in, m->in + m->in_at, m->in_n - m->in_at);
			m->in_n -= m->in_at; m->in_at = 0;
			uint32_t k = rd(m->fd, m->at, m->in + m->in_n, MP3_IN - m->in_n);
			if (!k) m->at = m->length;
			m->at += k; m->in_n += (int)k;
		}
		mp3dec_frame_info_t f;
		int n = mp3dec_decode_frame(m->mp3, m->in + m->in_at, m->in_n - m->in_at, m->out, &f);
		if (!f.frame_bytes) return false;
		m->in_at += f.frame_bytes;
		if (!n) continue;
		if (!m->rate) { m->rate = f.hz; m->ch = f.channels; m->kbps = f.bitrate_kbps; }
		if (f.channels != m->ch) {                          // rare: changes half way through
			if (m->ch == 1) for (int i = 0; i < n; i++) m->out[i] = (int16_t)((m->out[i * 2] + m->out[i * 2 + 1]) / 2);
			else for (int i = n - 1; i >= 0; i--) m->out[i * 2] = m->out[i * 2 + 1] = m->out[i];
		}
		m->out_n = n; m->out_at = 0;
		return true;
	}
}

static const char *open_mp3(Media *m)
{
	uint8_t h[10];
	m->fmt = MP3;
	m->mp3 = malloc(sizeof *m->mp3);
	if (!m->mp3 || !sound_buffers(m)) return "Not enough memory.";
	mp3dec_init(m->mp3);
	if (rd(m->fd, 0, h, 10) == 10 && !memcmp(h, "ID3", 3))      // skip the title and cover
		m->body = 10 + ((h[6] & 127) << 21 | (h[7] & 127) << 14 | (h[8] & 127) << 7 | (h[9] & 127));
	if (m->body > m->length) m->body = 0;
	m->at = m->body;
	if (!mp3_more(m) || m->rate < 4000 || m->kbps <= 0) return "This sound file cannot be read.";
	// variable bit rate files say how many frames they have
	uint32_t n = rd(m->fd, m->body, m->in, 512), frames = 0;
	for (uint32_t i = 0; i + 12 <= n && i < 200; i++)
		if ((!memcmp(m->in + i, "Xing", 4) || !memcmp(m->in + i, "Info", 4)) && (m->in[i + 7] & 1)) {
			frames = (uint32_t)m->in[i + 8] << 24 | m->in[i + 9] << 16 | m->in[i + 10] << 8 | m->in[i + 11];
			break;
		}
	uint32_t per = m->rate >= 32000 ? 1152 : 576;
	m->samples = frames && frames < 10000000 / per * 400 ? frames * per
	           : (uint32_t)((double)(m->length - m->body) * 8 / (m->kbps * 1000.0) * m->rate);
	media_seek_sound(m, 0);
	return NULL;
}

Media *media_open(const char *path, MediaKind k, const char **why)
{
	const char *w = NULL;
	Media *m = calloc(1, sizeof *m);
	if (!m) { *why = "Not enough memory."; return NULL; }
	m->kind = k;
	m->fd = open(path, O_RDONLY);
	off_t len = m->fd < 0 ? -1 : lseek(m->fd, 0, SEEK_END);
	if (len <= 0) w = "This file cannot be opened.";
	else {
		m->length = (uint32_t)len;
		if (k == M_VIDEO) w = open_avi(m);
		else if (k == M_AUDIO) {
			uint8_t h[4];
			w = rd(m->fd, 0, h, 4) == 4 && !memcmp(h, "RIFF", 4) ? open_wav(m) : open_mp3(m);
		} else if (m->length > FILE_MAX) w = "This picture is too large.";
		else if ((m->pic = malloc(sizeof *m->pic))) { m->pic[0] = (Pic){ 0, m->length }; m->npic = 1; }
		else w = "Not enough memory.";
	}
	if (!w) return m;
	media_close(m);
	*why = w;
	return NULL;
}

void media_close(Media *m)
{
	if (!m) return;
	if (m->fd >= 0) close(m->fd);
	free(m->pic); free(m->snd); free(m->buf); free(m->out); free(m->in); free(m->mp3); free(m->tmp);
	free(m);
}

int media_seconds(const Media *m)
{
	double v = m->fps > 0 ? m->npic / m->fps : 0, a = m->rate ? (double)m->samples / m->rate : 0;
	return (int)((m->fps > 0 ? v : a) + .5);
}
double media_fps(const Media *m) { return m->fps; }
int  media_frames(const Media *m) { return m->npic; }
int  media_rate(const Media *m) { return m->rate; }
int  media_channels(const Media *m) { return m->ch; }
bool media_date(const Media *m, Stamp *s) { if (m->dated) *s = m->stamp; return m->dated; }

// ------------------------------------------------------------------ pictures
static bool load(Media *m, int f, uint32_t *n)
{
	Pic p = m->pic[f];
	if (p.size > FILE_MAX) return false;
	if (p.size > m->cap_buf) {
		free(m->buf);
		m->cap_buf = p.size + p.size / 4;
		if (!(m->buf = malloc(m->cap_buf))) { m->cap_buf = 0; return false; }
	}
	*n = rd(m->fd, p.off, m->buf, p.size);
	m->loaded = *n;
	if (!m->dated) m->dated = exif_find(m->buf, *n < 4096 ? *n : 4096, &m->stamp);
	return *n > 0;
}

static void fill(Canvas c, uint16_t v) { for (int i = 0; i < c.w * c.h; i++) c.px[i] = v; }

// Scales to any size: needed for tall pictures, which would become tiny when only halved.
static bool show_scaled(Media *m, const uint8_t *jpeg, uint32_t n, Canvas c, uint16_t back, int turned, bool fine)
{
	int w, h, s = 0;
	if (!jpeg_size(jpeg, n, &w, &h)) return false;
	const int cw = turned ? c.h : c.w, ch = turned ? c.w : c.h;                  // as the person sees it
	int tw = cw, th = (int)((int64_t)h * cw / w);
	if (th > ch) { th = ch; tw = (int)((int64_t)w * ch / h); }
	if (tw < 1 || th < 1) return false;
	while (s < 3 && ((h >> (s + 1)) >= (fine ? th : th * 3 / 4) || ((w >> s) * (h >> s)) > 640 * 640)) s++;
	w >>= s; h >>= s;
	if (w < 1 || h < 1 || w > 2048 || h > 2048) return false;
	if (w * h > m->tmp_n) {
		free(m->tmp);
		m->tmp_n = (m->tmp = malloc(w * h * 2)) ? w * h : 0;
		if (!m->tmp) return false;
	}
	const Canvas t = { m->tmp, w, h };
	fill(t, back);
	if (!jpeg_draw(jpeg, n, s, t, 0, 0)) return false;
	fill(c, back);
	const int x0 = (cw - tw) / 2, y0 = (ch - th) / 2;
	for (int x = 0; x < tw; x++) {
		const uint16_t *from = t.px + x * w / tw * h + h - 1;
		const int px = x0 + x;
		// a step down in the picture is a step to the side on a turned screen
		uint16_t *to = turned == 0 ? c.px + px * c.h + c.h - 1 - y0 : turned == 1 ? c.px + (c.w - 1 - y0) * c.h + c.h - 1 - px : c.px + y0 * c.h + px;
		const int step = turned == 0 ? -1 : turned == 1 ? -c.h : c.h;
		for (int y = 0; y < th; y++, to += step) *to = from[-(y * h / th)];
	}
	return true;
}

static bool show(const uint8_t *jpeg, uint32_t n, Canvas c, uint16_t back, bool cover)
{
	int w, h, s = 0;
	if (!jpeg_size(jpeg, n, &w, &h)) return false;
	if (cover) while (s < 3 && (w >> (s + 1)) >= c.w - 8 && (h >> (s + 1)) >= c.h) s++;
	else if (!(w == 480 && h == 240)) while (s < 3 && ((w >> s) > c.w || (h >> s) > c.h)) s++;    // 480: its middle, like the 3DS Camera
	w >>= s; h >>= s;
	if (w < c.w || h < c.h) fill(c, back);
	return jpeg_draw(jpeg, n, s, c, (c.w - w) / 2, (c.h - h) / 2);
}

static bool draw(Media *m, int f, Canvas c, uint16_t back, bool cover, int *at)
{
	uint32_t n;
	if (f >= m->npic) f = m->npic - 1;
	while (f > 0 && !m->pic[f].size) f--;             // empty: the same picture again
	if (at) *at = f;
	if (f < 0 || !m->pic[f].size || !load(m, f, &n)) return false;
	if (!cover && media_tall(m)) return show_scaled(m, m->buf, n, c, back, 0, m->kind == M_PICTURE);
	return show(m->buf, n, c, back, cover);
}
bool media_tall(const Media *m) { int w, h; return m->kind != M_AUDIO && m->buf && jpeg_size(m->buf, m->loaded, &w, &h) && h > w; }
bool media_draw_turned(Media *m, int f, Canvas c, uint16_t back, int turned, bool fine)
{
	uint32_t n;
	if (f >= m->npic) f = m->npic - 1;
	while (f > 0 && !m->pic[f].size) f--;
	return f >= 0 && m->pic[f].size && load(m, f, &n) && show_scaled(m, m->buf, n, c, back, turned, fine);
}
bool media_draw(Media *m, int f, Canvas c, uint16_t back, int *at) { return draw(m, f, c, back, false, at); }
bool media_draw_right(Media *m, Canvas c, uint16_t back)
{
	uint32_t at, n;
	return m->kind == M_PICTURE && m->buf && mpf_second(m->buf, m->loaded, &at, &n)
	    && (media_tall(m) ? show_scaled(m, m->buf + at, n, c, back, 0, true) : show(m->buf + at, n, c, back, false));
}
bool media_thumb(Media *m, Canvas c, uint16_t back) { return draw(m, 0, c, back, true, NULL); }

// --------------------------------------------------------------------- sound
static const int16_t steps[89] = {
	7,8,9,10,11,12,13,14,16,17,19,21,23,25,28,31,34,37,41,45,50,55,60,66,73,80,88,97,107,118,130,143,
	157,173,190,209,230,253,279,307,337,371,408,449,494,544,598,658,724,796,876,963,1060,1166,1282,1411,
	1552,1707,1878,2066,2272,2499,2749,3024,3327,3660,4026,4428,4871,5358,5894,6484,7132,7845,8630,9493,
	10442,11487,12635,13899,15289,16818,18500,20350,22385,24623,27086,29794,32767 };
static const int8_t moves[8] = { -1, -1, -1, -1, 2, 4, 6, 8 };

static int ima_block(const uint8_t *p, int n, int ch, int16_t *out)
{
	const int per = (n - 4 * ch) * 2 / ch + 1;
	for (int c = 0; c < ch; c++) {
		int v = (int16_t)r16(p + c * 4), i = p[c * 4 + 2];
		int16_t *o = out + c;
		if (i > 88) i = 88;
		*o = (int16_t)v; o += ch;
		for (int k = 0; k < per - 1; k++, o += ch) {
			// four bytes for each channel in turn
			const int byte = 4 * ch + (k >> 3) * 4 * ch + c * 4 + ((k & 7) >> 1);
			if (byte >= n) { *o = (int16_t)v; continue; }
			int code = k & 1 ? p[byte] >> 4 : p[byte] & 15, st = steps[i], d = st >> 3;
			if (code & 4) d += st;
			if (code & 2) d += st >> 1;
			if (code & 1) d += st >> 2;
			v += code & 8 ? -d : d;
			if (v > 32767) v = 32767; else if (v < -32768) v = -32768;
			i += moves[code & 7];
			if (i < 0) i = 0; else if (i > 88) i = 88;
			*o = (int16_t)v;
		}
	}
	return per;
}

static bool piece(Media *m)                // decodes the next piece into out
{
	if (m->fmt == MP3) return mp3_more(m);
	if (m->next >= m->nsnd) return false;
	Snd s = m->snd[m->next++];
	uint32_t want = samples_in(m, s.size), n = rd(m->fd, s.off, m->in, s.size);
	if (n < s.size) memset(m->in + n, m->fmt == PCM8 ? 128 : 0, s.size - n);
	if (m->fmt == PCM16) for (uint32_t i = 0; i < want * m->ch; i++) m->out[i] = (int16_t)r16(m->in + i * 2);
	else if (m->fmt == PCM8) for (uint32_t i = 0; i < want * m->ch; i++) m->out[i] = (int16_t)((m->in[i] - 128) * 256);
	else {
		int o = 0;
		for (uint32_t i = 0; i < s.size; i += m->align) {
			int k = s.size - i < (uint32_t)m->align ? (int)(s.size - i) : m->align;
			if (k > 4 * m->ch) o += ima_block(m->in + i, k, m->ch, m->out + o * m->ch);
		}
		want = o;
	}
	m->out_n = (int)want; m->out_at = 0;
	return true;
}

int media_sound(Media *m, int16_t *out, int max)
{
	int done = 0;
	while (m->rate && done < max) {
		if (m->out_at >= m->out_n && !piece(m)) break;
		int k = m->out_n - m->out_at;
		if (k > max - done) k = max - done;
		memcpy(out + done * m->ch, m->out + m->out_at * m->ch, k * m->ch * sizeof *out);
		m->out_at += k; done += k;
	}
	return done;
}

void media_seek_sound(Media *m, double sec)
{
	if (!m->rate) return;
	uint32_t t = sec <= 0 ? 0 : (uint32_t)(sec * m->rate);
	m->out_n = m->out_at = 0;
	if (m->fmt == MP3) {
		double part = m->samples ? (double)t / m->samples : 0;
		m->at = m->body + (uint32_t)((m->length - m->body) * (part > 1 ? 1 : part));
		m->in_n = m->in_at = 0;
		mp3dec_init(m->mp3);
		return;
	}
	int lo = 0, hi = m->nsnd;                               // last piece that starts at or before t
	while (hi - lo > 1) { int mid = (lo + hi) / 2; if (m->snd[mid].start <= t) lo = mid; else hi = mid; }
	m->next = t >= m->samples ? m->nsnd : lo;
	if (m->next < m->nsnd && piece(m)) {
		uint32_t skip = t - m->snd[lo].start;
		m->out_at = skip < (uint32_t)m->out_n ? (int)skip : m->out_n;
	}
}

bool media_peek(const char *path, Stamp *s)
{
	uint8_t *b = malloc(4096);
	int fd = open(path, O_RDONLY);
	bool ok = b && fd >= 0 && exif_find(b, rd(fd, 0, b, 4096), s);
	if (fd >= 0) close(fd);
	free(b);
	return ok;
}
