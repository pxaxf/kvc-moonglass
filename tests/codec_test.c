// Encodes test screens in every pixel format, decodes them, and compares.
#include "../common/strip_enc.h"
#include "../common/strip_dec.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static int g_fine;
static double run(const uint8_t *rgb, int fmt, bool half, int quality, size_t *total)
{
	static const int bpps[5] = {4,3,2,2,2};
	int bpp = bpps[fmt], stride = 240 * bpp;
	static uint8_t fb[400 * 240 * 4]; static uint8_t Y[416 * 256], U[208 * 128], V[208 * 128];
	for (int x = 0; x < 400; x++) for (int y = 0; y < 240; y++) {
		const uint8_t *s = rgb + (y * 400 + x) * 3; uint8_t *p = fb + x * stride + (239 - y) * bpp; int r = s[0], g = s[1], b = s[2]; uint16_t v;
		switch (fmt) {
		case 0: p[0] = 255; p[1] = b; p[2] = g; p[3] = r; break;
		case 1: p[0] = b; p[1] = g; p[2] = r; break;
		case 2: v = (r >> 3) << 11 | (g >> 2) << 5 | b >> 3; memcpy(p, &v, 2); break;
		case 3: v = (r >> 3) << 11 | (g >> 3) << 6 | (b >> 3) << 1 | 1; memcpy(p, &v, 2); break;
		default: v = (r >> 4) << 12 | (g >> 4) << 8 | (b >> 4) << 4 | 15; memcpy(p, &v, 2);
		}
	}
	Quant q, qf; BlockWork w; uint32_t fine; quant_set(&qf, 88); static uint8_t out[16384]; quant_set(&q, quality); *total = 0;
	int sc = half ? 32 : 16, n = (400 + sc - 1) / sc;
	for (int i = 0; i < n; i++) {
		int cols = 400 - i * sc < sc ? 400 - i * sc : sc;
		size_t len = strip_encode(&w, fb + i * sc * stride, fmt, stride, 1, cols, half, 0x7FFF, g_fine && i % 5 == 4 ? 0x0F0F : 0, &q, &qf, out, sizeof out);
		if (!len) { printf("strip %d did not fit\n", i); exit(1); }
		*total += len;
		if (!strip_decode(out, len, half ? 8 : 15, 0x7FFF, quality, 88, Y + i * 16 * 256, U + i * 8 * 128, V + i * 8 * 128, 256, &fine)) { printf("strip %d damaged\n", i); exit(1); }
	}
	double e = 0;
	for (int x = 0; x < 400; x++) for (int y = 0; y < 240; y++) {
		int r = half ? x / 2 : x, c = half ? (239 - y) / 2 : 239 - y;
		double L = Y[r * 256 + c], u = U[(r / 2) * 128 + c / 2] - 128., v = V[(r / 2) * 128 + c / 2] - 128.;
		double o[3] = { L + 1.402 * v, L - .344 * u - .714 * v, L + 1.772 * u };
		for (int k = 0; k < 3; k++) { double t = o[k] < 0 ? 0 : o[k] > 255 ? 255 : o[k]; t -= rgb[(y * 400 + x) * 3 + k]; e += t * t; }
	}
	return 10 * log10(255 * 255 / (e / (400 * 240 * 3)));
}
int main(int argc, char **argv)
{
	static uint8_t img[400 * 240 * 3]; size_t n; int bad = 0;
	strip_init();
	for (int a = 1; a < argc; a++) {
		FILE *f = fopen(argv[a], "rb"); if (!f || fread(img, 1, sizeof img, f) != sizeof img) return 1; fclose(f);
		for (int fmt = 0; fmt < 5; fmt++) for (int h = 0; h < 2; h++) { double p = run(img, fmt, h, 70, &n); printf("%s fmt %d %s: %5zu bytes, %.1f dB\n", argv[a], fmt, h ? "half" : "full", n, p); }
		for (int q = 30; q <= 90; q += 20) { double p = run(img, 1, false, q, &n); printf("  quality %d: %zu bytes, %.1f dB\n", q, n, p); 
			// a reference JPEG of fight.rgb has 23.4, 24.5, 25.7 and 27.4 dB; its colours are smoothed, these here are not
			static const double least[4] = { 22.5, 23.5, 24.5, 26.4 }; if (p < least[(q - 30) / 20]) bad = 1; }
	}
	for (size_t i = 0; i < sizeof img; i++) img[i] = (uint8_t)rand();              // the worst there is
	g_fine = 1;
	double p = run(img, 1, false, 90, &n); printf("noise at 90: %zu bytes, %.1f dB\n", n, p);
	return bad;
}
