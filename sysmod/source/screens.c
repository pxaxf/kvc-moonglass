#include "screens.h"
#include "hw.h"
#include "jpeg.h"
#include "mem.h"
#include <string.h>

#define TOP_CAP    (800 * 240 * 3)       // the largest top screen: 800 columns, 24 bit
#define BOTTOM_CAP (320 * 240 * 4)
#define NBUF 2

typedef struct { Frame f; u8 *px[2]; FbInfo fb[2]; bool ok[2]; bool both; } Shot;
static Shot shots[NBUF];
static LightLock lock;
static int newest = -1;
static u32 seq;
static Thread thread;
static volatile bool quit;
static volatile u64 hold_until;
static int fps_;
static bool both_;

// -------------------------------------------------------- pixels -> YUYV rows
static inline u32 rgb(const u8 *p, u32 fmt)       // -> 0x00RRGGBB
{
	u32 v;
	switch (fmt) {
	case 0:  return (u32)p[3] << 16 | p[2] << 8 | p[1];                       // RGBA8
	case 1:  return (u32)p[2] << 16 | p[1] << 8 | p[0];                       // BGR8
	case 2:  v = p[0] | p[1] << 8; return (v & 0xF800) << 8 | (v & 0x07E0) << 5 | (v & 0x1F) << 3;
	case 3:  v = p[0] | p[1] << 8; return (v & 0xF800) << 8 | (v & 0x07C0) << 5 | (v & 0x3E) << 2;
	default: v = p[0] | p[1] << 8; return (v & 0xF000) << 8 | (v & 0x0F00) << 4 | (v & 0xF0);
	}
}

// Sixteen rows starting at y0 of one screen, `w` columns, into YUYV with `x0` columns of margin.
static void rows8(const u8 *px, const FbInfo *fb, int w, int y0, u8 *out, int x0, int pitch)
{
	static const u8 bpps[5] = { 4, 3, 2, 2, 2 };
	const int bpp = bpps[fb->fmt], step = fb->cols == 800 ? 2 : 1;
	const u32 fmt = fb->fmt;
	for (int x = 0; x < w; x += 2) {
		const u8 *a = px + x * step * fb->stride + (239 - y0) * bpp;
		const u8 *b = a + step * fb->stride;
		u8 *o = out + (x0 + x) * 2;
		for (int r = 0; r < 16; r++, a -= bpp, b -= bpp, o += pitch) {
			u32 p = rgb(a, fmt), q = rgb(b, fmt);
			int r0 = p >> 16, g0 = p >> 8 & 255, b0 = p & 255;
			int r1 = q >> 16, g1 = q >> 8 & 255, b1 = q & 255;
			int l0 = (77 * r0 + 150 * g0 + 29 * b0) >> 8, l1 = (77 * r1 + 150 * g1 + 29 * b1) >> 8;
			int l = (l0 + l1) >> 1;
			int u = ((((b0 + b1) >> 1) - l) * 144 >> 8) + 128, v = ((((r0 + r1) >> 1) - l) * 183 >> 8) + 128;
			o[0] = (u8)l0; o[2] = (u8)l1;
			o[1] = (u8)(u < 0 ? 0 : u > 255 ? 255 : u);
			o[3] = (u8)(v < 0 ? 0 : v > 255 ? 255 : v);
		}
	}
}

static size_t encode_shot(Frame *f, u8 *dst, size_t cap)
{
	static u8 strip[960 * 16] __attribute__((aligned(4)));
	Shot *s = (Shot *)f;
	// both screens: 400 wide. The top one alone: 480 as in 3DS Camera videos,
	// which that program shows with the 40 columns on each side cut off.
	const int w = s->both ? 400 : 480, margin = s->both ? 0 : 40;
	jpeg_begin(w, s->both ? 480 : 240, dst, cap);
	for (int sc = 0; sc < (s->both ? 2 : 1); sc++)
		for (int y = 0; y < 240; y += 16) {
			if (sc || margin || !s->ok[sc]) for (u32 i = 0; i < sizeof strip / 4; i++) ((u32 *)strip)[i] = 0x80008000;
			if (s->ok[sc]) rows8(s->px[sc], &s->fb[sc], sc ? 320 : 400, y, strip, sc ? 40 : margin, w * 2);
			jpeg_strip(strip);
		}
	return jpeg_end();
}

// ------------------------------------------------------------------- capture
static void shoot(Shot *s)
{
	static FbInfo last[2];
	static u64 changed[2];
	u64 now = svcGetSystemTick();
	for (int sc = 0; sc < (both_ ? 2 : 1); sc++) {
		FbInfo fb = hw_fb(sc);
		s->ok[sc] = false;
		if (!fb.pa) continue;
		bool vram = fb.pa < 0x20000000u, was = last[sc].pa < 0x20000000u;
		if (fb.fmt != last[sc].fmt || fb.stride != last[sc].stride || fb.cols != last[sc].cols || vram != was)
			changed[sc] = now;
		last[sc] = fb;
		// a program that just changed the mode may still be setting the screen up
		if (now - changed[sc] < SYSCLOCK_ARM11 / 5) continue;
		u32 size = fb.cols * fb.stride;
		if (size > (sc ? BOTTOM_CAP : TOP_CAP)) continue;
		s->fb[sc] = fb;
		s->ok[sc] = hw_fb_copy(sc, &fb, s->px[sc], size);
	}
}

static void screens_thread(void *arg)
{
	(void)arg;
	u64 next = svcGetSystemTick();
	while (!quit) {
		s64 wait = (s64)(next - svcGetSystemTick());
		if (wait > 0) { svcSleepThread(wait * 1000 / 268); if (quit) break; }
		u64 now = svcGetSystemTick();
		// a little faster than needed, so that no time slot is missed by a hair
		next += SYSCLOCK_ARM11 / fps_ * 4 / 5;
		if (next < now) next = now + SYSCLOCK_ARM11 / fps_ / 2;
		if (now < hold_until) continue;

		int n = -1;
		LightLock_Lock(&lock);
		for (int i = 0; i < NBUF; i++) if (i != newest && !shots[i].f.refs) n = i;
		LightLock_Unlock(&lock);
		if (n < 0) continue;                    // the encoder is behind: a repeated picture
		shoot(&shots[n]);
		if (!shots[n].ok[0] && !shots[n].ok[1]) continue;
		LightLock_Lock(&lock);
		shots[n].both = both_;
		shots[n].f.tick = now;
		shots[n].f.seq = ++seq;
		newest = n;
		LightLock_Unlock(&lock);
		LightEvent_Signal(&camera_frame_event);
	}
}

bool screens_setup(bool both)
{
	LightLock_Init(&lock);
	LightEvent_Init(&camera_frame_event, RESET_ONESHOT);
	newest = -1;
	for (int i = 0; i < NBUF; i++) {
		memset(&shots[i], 0, sizeof shots[i]);
		shots[i].f.encode = encode_shot;
		if (!(shots[i].px[0] = big_alloc(TOP_CAP))) return false;
		if (both && !(shots[i].px[1] = big_alloc(BOTTOM_CAP))) return false;
	}
	return true;
}

bool screens_start(bool both, int fps)
{
	both_ = both; fps_ = fps; quit = false; hold_until = 0;
	hw_forget_app();
	thread = threadCreate(screens_thread, NULL, 0x1000, 0x28, 1, false);
	return thread != NULL;
}

void screens_stop(void)
{
	if (!thread) return;
	quit = true;
	threadJoin(thread, U64_MAX);
	threadFree(thread);
	thread = NULL;
	LightLock_Lock(&lock);
	newest = -1;
	LightLock_Unlock(&lock);
}

void screens_hold(int ms)
{
	hw_forget_app();
	hold_until = svcGetSystemTick() + (u64)ms * (SYSCLOCK_ARM11 / 1000);
}

Frame *screens_acquire(u32 last)
{
	Frame *f = NULL;
	LightLock_Lock(&lock);
	if (newest >= 0 && shots[newest].f.seq != last) { f = &shots[newest].f; f->refs++; }
	LightLock_Unlock(&lock);
	return f;
}

void screens_release(Frame *f)
{
	LightLock_Lock(&lock);
	f->refs--;
	LightLock_Unlock(&lock);
}
