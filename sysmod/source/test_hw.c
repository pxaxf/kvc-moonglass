// Stands in for hw.c and mic_hw.c in the emulator test build: a moving picture
// in each pixel format, a 440 Hz tone, and a scripted button.
#include "hw.h"
#include "mem.h"
#include "mic.h"
#include "shared_config.h"
#include <malloc.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

bool hw_new3ds;
static u64 t0;
static u8 *blocks[16]; static int nblocks;
void *big_alloc(u32 n) { return blocks[nblocks++] = memalign(0x1000, n); }
void big_free_all(void) { while (nblocks) free(blocks[--nblocks]); }
void test_init(void)
{
	Settings s = { 40, 0, 0, SRC_BOTH, HK_L_SELECT, 0 };
	gfxInitDefault(); consoleInit(GFX_TOP, NULL); printf("module test\n");
	mkdir("sdmc:/3ds", 0777); mkdir(MG_DIR, 0777);
	FILE *f = fopen(MG_CONFIG, "r");
	if (f) fclose(f);
	else if ((f = fopen(MG_CONFIG, "w"))) { fprintf(f, "%d %d %d %d %d\n", s.gain, s.mode, s.front, s.source, s.hotkey); fclose(f); }
	t0 = svcGetSystemTick();
}
static u32 ms(void) { return (u32)((svcGetSystemTick() - t0) / (SYSCLOCK_ARM11 / 1000)); }
void hw_init(void) { APT_CheckNew3DS(&hw_new3ds); }
u32  hw_pad(void) { u32 t = ms() % 16000; return (t > 2000 && t < 2200) || (t > 13000 && t < 13200) ? KEY_L | KEY_SELECT : 0; }
FbInfo hw_fb(int s)
{
	static const u8 bpp[5] = {4, 3, 2, 2, 2};
	u32 fmt = (ms() / 2500 + s) % 5;
	return (FbInfo){ 0x18000000u, fmt, 240 * bpp[fmt], s ? 320 : 400 };
}
bool hw_fb_copy(int s, const FbInfo *f, u8 *d, u32 size)
{
	(void)size;
	u32 bar = ms() / 8 % f->cols;
	for (u32 x = 0; x < f->cols; x++) for (u32 y = 0; y < 240; y++) {
		u32 r = x * 255 / f->cols, g = y * 255 / 239, b = s ? 200 : 40;
		if (x >= bar && x < bar + 12) r = g = b = 255;
		u8 *p = d + x * f->stride + (239 - y) * (f->stride / 240);
		u16 v;
		switch (f->fmt) {
		case 0: p[0] = 255; p[1] = b; p[2] = g; p[3] = r; break;
		case 1: p[0] = b; p[1] = g; p[2] = r; break;
		case 2: v = (r >> 3) << 11 | (g >> 2) << 5 | b >> 3; memcpy(p, &v, 2); break;
		case 3: v = (r >> 3) << 11 | (g >> 3) << 6 | (b >> 3) << 1 | 1; memcpy(p, &v, 2); break;
		default: v = (r >> 4) << 12 | (g >> 4) << 8 | (b >> 4) << 4 | 15; memcpy(p, &v, 2);
		}
	}
	return true;
}
void hw_forget_app(void) {}
u64  hw_app_tid(void) { return 0; }
bool hw_module_present(u64 t) { (void)t; return false; }
bool hw_extended_memory(void) { return false; }
Handle hw_steal(const char *s) { (void)s; return 0; }
u32  hw_front_applet(void) { return 0; }

static u64 m0, pos;
static s16 tone[16364 / 4];                       // 110 whole periods of 440 Hz
bool mic_setup(void) { for (int i = 0; i < 4091; i++) tone[i] = (s16)(9000 * sinf(2 * M_PI * 110 * i / 4091)); return true; }
bool mic_start(void) { m0 = svcGetSystemTick(); pos = 0; return true; }
void mic_stop(void) {}
void mic_teardown(void) {}
void mic_step(void) {}
void mic_want_jack(bool on) { (void)on; }
void mic_set_gain(int g) { (void)g; }
static u64 due(void) { return (svcGetSystemTick() - m0) / 16384; }
void mic_discard(void) { pos = due(); }
int  mic_read(s16 *d, int max) { int n = 0; u64 e = due(); while (pos < e && n < max) d[n++] = tone[pos++ % 4091]; return n; }
