#include "strip_dec.h"
#include "tables.h"
#include <math.h>
#include <string.h>

typedef struct { uint16_t sym[65536 >> 7]; uint8_t len[65536 >> 7]; int32_t maxc[18]; int delta[17]; const uint8_t *vals; } Dec;
static Dec d_dc[2], d_ac[2];
static float basis[8][8];
static int ready;

static void build(Dec *d, const uint8_t *bits, const uint8_t *vals)
{
	int code = 0, k = 0;
	memset(d, 0, sizeof *d);
	d->vals = vals;
	for (int l = 1; l <= 16; l++) {
		d->delta[l] = k - code;
		for (int i = 0; i < bits[l - 1]; i++, code++, k++)
			if (l <= 9) for (int j = 0; j < 1 << (9 - l); j++) { d->sym[code << (9 - l) | j] = vals[k]; d->len[code << (9 - l) | j] = (uint8_t)l; }
		d->maxc[l] = bits[l - 1] ? code << (16 - l) : 0;
		code <<= 1;
	}
}
static void init(void)
{
	for (int t = 0; t < 2; t++) { build(&d_dc[t], dc_bits[t], dc_vals); build(&d_ac[t], ac_bits[t], ac_vals[t]); }
	for (int x = 0; x < 8; x++) for (int u = 0; u < 8; u++)
		basis[x][u] = (float)((u ? 0.5 : 0.35355339059327) * cos((2 * x + 1) * u * 3.14159265358979 / 16));
	ready = 1;
}

typedef struct { const uint8_t *p, *e; uint64_t acc; int n, over; } In;
static void need(In *b) { while (b->n <= 48) { b->acc |= (uint64_t)(b->p < b->e ? *b->p : (b->over++, 0)) << (56 - b->n); b->p++; b->n += 8; } }
static unsigned take(In *b, int n) { if (!n) return 0; unsigned v = (unsigned)(b->acc >> (64 - n)); b->acc <<= n; b->n -= n; return v; }
static int symbol(In *b, const Dec *d)
{
	unsigned w = (unsigned)(b->acc >> 48), i = w >> 7;
	if (d->len[i]) { take(b, d->len[i]); return d->sym[i]; }
	for (int l = 10; l <= 16; l++) if (d->maxc[l] && (int32_t)w < d->maxc[l]) { int c = (int)take(b, l), k = c + d->delta[l]; return k >= 0 && k < 162 ? d->vals[k] : -1; }
	return -1;
}
static int extend(unsigned v, int n) { return n && v < 1u << (n - 1) ? (int)v - (1 << n) + 1 : (int)v; }

static int block(In *b, int t, const float *q, int *dc, uint8_t *out, int pitch)
{
	float c[64] = {0}, m[64];
	int cols = 1;                                   // bit u: column u has something
	need(b);
	int n = symbol(b, &d_dc[t]);
	if (n < 0) return 0;
	*dc += extend(take(b, n), n);
	c[0] = *dc * q[0];
	int k = 1;
	while (k < 64) {
		need(b);
		int s = symbol(b, &d_ac[t]);
		if (s < 0) return 0;
		if (!s) break;
		k += s >> 4;
		n = s & 15;
		if (n) { if (k > 63) return 0; c[zigzag[k]] = extend(take(b, n), n) * q[k]; cols |= 1 << (zigzag[k] & 7); }
		k++;
	}
	if (k == 1) {
		float v = c[0] * .125f + 128.5f;
		for (int y = 0; y < 8; y++, out += pitch) memset(out, v < 0 ? 0 : v > 255 ? 255 : (int)v, 8);
		return 1;
	}
	for (int u = 0; u < 8; u++) for (int y = 0; y < 8; y++) {
		float s = 0;
		if (cols >> u & 1) for (int v = 0; v < 8; v++) s += basis[y][v] * c[v * 8 + u];
		m[y * 8 + u] = s;
	}
	for (int y = 0; y < 8; y++, out += pitch) for (int x = 0; x < 8; x++) {
		float s = 128.5f;
		for (int u = 0; u < 8; u++) s += basis[x][u] * m[y * 8 + u];
		out[x] = (uint8_t)(s < 0 ? 0 : s > 255 ? 255 : s);
	}
	return 1;
}

int strip_decode(const uint8_t *src, size_t n, int blocks, uint32_t mask, int quality, int quality_fine,
                 uint8_t *y, uint8_t *cb, uint8_t *cr, int pitch, uint32_t *fine)
{
	if (!ready) init();
	if (quality < 1 || quality > 100 || quality_fine < 1 || quality_fine > 100) return 0;
	float q[2][2][64];
	for (int f = 0; f < 2; f++) for (int t = 0; t < 2; t++) for (int i = 0; i < 64; i++)
		q[f][t][i] = (float)quant_step(t, zigzag[i], f ? quality_fine : quality);
	In b = { src, src + n, 0, 0, 0 };
	int dc[2][3] = {{0}};
	*fine = 0;
	for (int m = 0; m < blocks; m++, y += 16, cb += 8, cr += 8) {
		if (!(mask >> m & 1)) continue;
		need(&b);
		int f = (int)take(&b, 1);
		if (f) *fine |= 1u << m;
		if (!block(&b, 0, q[f][0], &dc[f][0], y, pitch) || !block(&b, 0, q[f][0], &dc[f][0], y + 8, pitch) ||
		    !block(&b, 0, q[f][0], &dc[f][0], y + 8 * pitch, pitch) || !block(&b, 0, q[f][0], &dc[f][0], y + 8 * pitch + 8, pitch) ||
		    !block(&b, 1, q[f][1], &dc[f][1], cb, pitch / 2) || !block(&b, 1, q[f][1], &dc[f][2], cr, pitch / 2)) return 0;
	}
	return b.over <= 8;
}
