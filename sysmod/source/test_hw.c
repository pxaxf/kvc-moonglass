// Stands in for hw.c in the emulator test build: made-up screens in every pixel format
// and a 440 Hz tone. /3ds/mooncast/test0.bin and test1.bin, if there, are the pictures
// (a screen as it lies in memory, BGR8).
#include "hw.h"
#include "config.h"
#include <malloc.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

bool hw_new3ds;
static u64 t0;
static u8 *blocks[16], *pic[2]; static int nblocks;
void *big_alloc(u32 n) { return blocks[nblocks++] = memalign(0x1000, n); }
void big_free_all(void) { while (nblocks) free(blocks[--nblocks]); }
void *soc_alloc(u32 n) { return memalign(0x1000, n); }
void test_init(void)
{
	gfxInitDefault(); consoleInit(GFX_TOP, NULL); printf("Mooncast module test\n");
	mkdir("sdmc:/3ds", 0777); mkdir(CAST_DIR, 0777);
	Settings s;
	if (!settings_load(&s)) { FILE *f = fopen(CAST_CONFIG, "w"); if (f) { fprintf(f, "4711 1\n"); fclose(f); } }
	for (int i = 0; i < 2; i++) {
		char n[64]; u32 size = (i ? 320 : 400) * 720;
		snprintf(n, sizeof n, CAST_DIR "/test%d.bin", i);
		FILE *f = fopen(n, "rb");
		if (f && (pic[i] = malloc(size)) && fread(pic[i], 1, size, f) != size) { free(pic[i]); pic[i] = NULL; }
		if (f) fclose(f);
	}
	t0 = svcGetSystemTick();
}
static u32 ms(void) { return (u32)((svcGetSystemTick() - t0) / (SYSCLOCK_ARM11 / 1000)); }
void hw_init(void) { APT_CheckNew3DS(&hw_new3ds); }
FbInfo hw_fb(int s)
{
	static const u8 bpp[5] = {4, 3, 2, 2, 2};
	u32 fmt = pic[s] ? 1 : (ms() / 5000 + s) % 5;
	return (FbInfo){ 0x18000000u + ms() / 33 % 2 * 0x100000, fmt, 240 * bpp[fmt], s ? 320 : 400 };
}
bool hw_fb_copy(const FbInfo *f, u8 *d, u32 size)
{
	int s = f->cols == 320;
	if (pic[s]) {                                            // the top one slides, the bottom one rests
		u32 off = s ? 0 : ms() / 12 % 400 * f->stride;
		memcpy(d, pic[s] + off, size - off);
		memcpy(d + size - off, pic[s], off);
		return true;
	}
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
Running hw_running(void) { return (Running){ 0x000400000F4B5D00ull, true, false }; }
bool hw_extended_memory(void) { return false; }
bool hw_lid_open(void) { return true; }
int  hw_battery(void) { return 4; }
bool hw_dsp_on(void) { return true; }
void hw_dsp_read(int r, u32 *dst)                        // blocks of 160 samples in turn, as the DSP does it
{
	u64 at = (svcGetSystemTick() - t0) / 8192;           // samples so far (32.7 kHz)
	u64 b = at / 160;
	if ((int)(b & 1) != r) b--;
	for (int i = 0; i < 160; i++) {
		u32 k = (u32)((b * 160 + i) % 32728);
		s16 v = (s16)(8000 * sinf(2 * M_PI * 440 * k / 32728.f));
		dst[i] = (u16)v | (u32)(u16)(s16)(v / 2) << 16;
	}
}
