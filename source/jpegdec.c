#include "jpegdec.h"
#include "jpeg.h"
#include <string.h>

static const uint8_t zz[64] = {
	 0, 1, 8,16, 9, 2, 3,10,17,24,32,25,18,11, 4, 5, 12,19,26,33,40,48,41,34,27,20,13, 6, 7,14,21,28,
	35,42,49,56,57,50,43,36,29,22,15,23,30,37,44,51, 58,59,52,45,38,31,39,46,53,60,61,54,47,55,62,63 };

#define LOOK 9
typedef struct { uint16_t look[1 << LOOK]; int32_t max[18]; int32_t delta[17]; uint8_t vals[256]; bool set; } Huff;
typedef struct { int h, v, tq, td, ta, dc; } Comp;

static struct {
	const uint8_t *p, *end;
	uint32_t bits; int nbits;
	bool marker;                       // ran into a marker: only zeros follow
	int over;                          // how many of those were used
	Huff dc[2], ac[2];
	uint16_t q[4][64];
	Comp c[3];
	int ncomp, w, h, restart;
} d;

static void make_huff(Huff *t, const uint8_t *bits, const uint8_t *vals, int n)
{
	memset(t, 0, sizeof *t);
	memcpy(t->vals, vals, n);
	int code = 0, k = 0;
	for (int len = 1; len <= 16; len++) {
		t->delta[len] = k - code;
		for (int i = 0; i < bits[len - 1] && k < n; i++, k++, code++)
			if (len <= LOOK && code < 1 << len)
				for (int j = 0; j < 1 << (LOOK - len); j++) t->look[code << (LOOK - len) | j] = (uint16_t)(len << 8 | vals[k]);
		t->max[len] = bits[len - 1] ? code << (16 - len) : 0;   // first code that is too large
		if (!bits[len - 1]) t->max[len] = len > 1 ? t->max[len - 1] : 0;
		code <<= 1;
	}
	t->max[17] = 0x7FFFFFFF;
	t->set = true;
}

static void refill(void)
{
	while (d.nbits <= 24) {
		uint32_t b = 0;
		if (d.marker) d.over++;
		else {
			if (d.p >= d.end) d.marker = true;
			else if ((b = *d.p) == 0xFF) {
				if (d.p + 1 < d.end && d.p[1] == 0) d.p += 2;
				else { d.marker = true; b = 0; }
			} else d.p++;
		}
		d.bits |= b << (24 - d.nbits);
		d.nbits += 8;
	}
}

static inline int huff(const Huff *t)
{
	if (d.nbits < 16) refill();
	int e = t->look[d.bits >> (32 - LOOK)];
	if (e) { d.bits <<= e >> 8; d.nbits -= e >> 8; return e & 255; }
	int32_t c = (int32_t)(d.bits >> 16);
	int len = LOOK + 1;
	while (len < 17 && c >= t->max[len]) len++;
	if (len > 16) { d.marker = true; d.bits = 0; return 0; }
	d.bits <<= len; d.nbits -= len;
	return t->vals[((c >> (16 - len)) + t->delta[len]) & 255];
}

static inline int extend(int n)            // n: 1..15
{
	if (d.nbits < n) refill();
	int v = (int)(d.bits >> (32 - n));
	d.bits <<= n; d.nbits -= n;
	return v < 1 << (n - 1) ? v - (1 << n) + 1 : v;
}

static inline int limit(int v) { return v < -4095 ? -4095 : v > 4095 ? 4095 : v; }
static inline uint8_t clip(int v) { return (unsigned)v > 255 ? (v < 0 ? 0 : 255) : (uint8_t)v; }

// Reads one block; returns the zigzag number of the last value that is not zero.
static int block(Comp *c, int32_t *b)
{
	const uint16_t *q = d.q[c->tq];
	const Huff *ac = &d.ac[c->ta];
	int n = huff(&d.dc[c->td]) & 15, last = 0;
	if (n) c->dc = (int16_t)(c->dc + extend(n));
	b[0] = limit(c->dc * q[0]);
	for (int k = 1; k < 64; k++) {
		int rs = huff(ac), s = rs & 15;
		k += rs >> 4;
		if (!s) { if (rs != 0xF0) break; continue; }
		if (k > 63) break;
		b[zz[k]] = limit(extend(s) * q[k]);
		last = k;
	}
	return last;
}

// ------------------------------------------------------------- inverse DCT
#define F(x) ((int32_t)((x) * 8192 + .5))
static inline void idct1(const int32_t *s, int st, int32_t *o, int shift)
{
	int32_t z1 = (s[2*st] + s[6*st]) * F(0.541196100), rnd = 1 << (shift - 1);
	int32_t t2 = z1 - s[6*st] * F(1.847759065), t3 = z1 + s[2*st] * F(0.765366865);
	int32_t t0 = (s[0] + s[4*st]) * 8192, t1 = (s[0] - s[4*st]) * 8192;
	int32_t e0 = t0 + t3 + rnd, e3 = t0 - t3 + rnd, e1 = t1 + t2 + rnd, e2 = t1 - t2 + rnd;
	int32_t a = s[7*st], b = s[5*st], c = s[3*st], e = s[1*st];
	int32_t x1 = a + e, x2 = b + c, x3 = a + c, x4 = b + e, x5 = (x3 + x4) * F(1.175875602);
	a *= F(0.298631336); b *= F(2.053119869); c *= F(3.072711026); e *= F(1.501321110);
	x1 *= -F(0.899976223); x2 *= -F(2.562915447);
	x3 = x5 - x3 * F(1.961570560); x4 = x5 - x4 * F(0.390180644);
	a += x1 + x3; b += x2 + x4; c += x2 + x3; e += x1 + x4;
	o[0] = (e0 + e) >> shift; o[7] = (e0 - e) >> shift;
	o[1] = (e1 + c) >> shift; o[6] = (e1 - c) >> shift;
	o[2] = (e2 + b) >> shift; o[5] = (e2 - b) >> shift;
	o[3] = (e3 + a) >> shift; o[4] = (e3 - a) >> shift;
}

static void idct(int32_t *b, int last, int half, uint8_t *out)     // out: rows of 16
{
	const int n = 8 >> half;
	if (!last || n == 1) {
		uint8_t v = clip((b[0] + 1028) >> 3);
		for (int y = 0; y < n; y++) memset(out + y * 16, v, n);
	} else if (n == 8) {
		int32_t t[64], r[8];
		for (int i = 0; i < 8; i++) {                       // columns, turned into rows of t
			const int32_t *s = b + i;
			if (!(s[8] | s[16] | s[24] | s[32] | s[40] | s[48] | s[56])) for (int k = 0; k < 8; k++) t[i * 8 + k] = s[0] * 4;
			else idct1(s, 8, t + i * 8, 11);
		}
		for (int y = 0; y < 8; y++, out += 16) {
			idct1(t + y, 8, r, 18);
			for (int x = 0; x < 8; x++) out[x] = clip(r[x] + 128);
		}
	} else if (n == 4) {                                    // the 16 lowest frequencies
		int32_t t[16];
		for (int pass = 0; pass < 2; pass++)
			for (int i = 0; i < 4; i++) {
				const int32_t *s = pass ? t + i : b + i;
				const int st = pass ? 4 : 8;
				int32_t e0 = (s[0] + s[2*st]) * F(0.5), e1 = (s[0] - s[2*st]) * F(0.5);
				int32_t o0 = s[st] * F(0.653281482) + s[3*st] * F(0.270598050), o1 = s[st] * F(0.270598050) - s[3*st] * F(0.653281482);
				if (!pass) {
					t[i*4] = (e0 + o0) >> 10; t[i*4 + 3] = (e0 - o0) >> 10; t[i*4 + 1] = (e1 + o1) >> 10; t[i*4 + 2] = (e1 - o1) >> 10;
				} else {
					const int32_t r = 128 * 131072 + 65536;
					uint8_t *p = out + i * 16;
					p[0] = clip((e0 + o0 + r) >> 17); p[3] = clip((e0 - o0 + r) >> 17);
					p[1] = clip((e1 + o1 + r) >> 17); p[2] = clip((e1 - o1 + r) >> 17);
				}
			}
	} else {
		int32_t a = b[0] + 1028, x = b[1], y = b[8], z = b[9];
		out[0] = clip((a + x + y + z) >> 3);  out[1]  = clip((a - x + y - z) >> 3);
		out[16] = clip((a + x - y - z) >> 3); out[17] = clip((a - x - y + z) >> 3);
	}
}

// ------------------------------------------------------------------ colours
static int16_t rv[256], gu[256], gv[256], bu[256];
static void tables(void)
{
	if (rv[255]) return;
	for (int i = 0; i < 256; i++) {
		rv[i] = (int16_t)((359 * (i - 128)) >> 8); gu[i] = (int16_t)((-88 * (i - 128)) >> 8);
		gv[i] = (int16_t)((-183 * (i - 128)) >> 8); bu[i] = (int16_t)((454 * (i - 128)) >> 8);
	}
}
static inline uint16_t rgb(int r, int g, int b) { return (uint16_t)((clip(r) >> 3) << 11 | (clip(g) >> 2) << 5 | clip(b) >> 3); }

static void put(Canvas c, int px, int py, int w, int h, uint8_t pl[3][256], bool grey)
{
	const int hu = d.c[1].h < d.c[0].h, hv = d.c[2].h < d.c[0].h, vs = d.c[1].v < d.c[0].v, vv = d.c[2].v < d.c[0].v;
	int x0 = px < 0 ? -px : 0, x1 = px + w > c.w ? c.w - px : w, y0 = py < 0 ? -py : 0, y1 = py + h > c.h ? c.h - py : h;
	if (y1 <= y0) return;
	for (int x = x0; x < x1; x++) {
		uint16_t *o = c.px + (px + x) * c.h + (c.h - 1 - py - y0);
		const uint8_t *l = pl[0] + x, *u = pl[1] + (x >> hu), *v = pl[2] + (x >> hv);
		if (grey) { for (int y = y0; y < y1; y++, o--) { int g = l[y * 16]; *o = rgb(g, g, g); } continue; }
		for (int y = y0; y < y1; ) {
			int U = u[(y >> vs) * 16], V = v[(y >> vv) * 16], r = rv[V], g = gu[U] + gv[V], b = bu[U], Y = l[y * 16];
			*o-- = rgb(Y + r, Y + g, Y + b);
			if (++y < y1 && vs && vv && (y & 1)) { Y = l[y * 16]; *o-- = rgb(Y + r, Y + g, Y + b); y++; }
		}
	}
}

// ------------------------------------------------------------------- header
static int u16(const uint8_t *p) { return p[0] << 8 | p[1]; }

static bool header(const uint8_t *p, size_t n, bool size_only)
{
	const uint8_t *end = p + n;
	bool sof = false;
	memset(d.dc, 0, sizeof d.dc); memset(d.ac, 0, sizeof d.ac); memset(d.q, 0, sizeof d.q);
	d.restart = 0;
	if (n < 4 || p[0] != 0xFF || p[1] != 0xD8) return false;
	for (p += 2; p + 4 <= end; ) {
		if (*p != 0xFF) return false;
		int m = p[1];
		if (m == 0xFF) { p++; continue; }
		int len = u16(p + 2);
		const uint8_t *s = p + 4, *e = p + 2 + len;
		if (len < 2 || e > end) return false;
		if (m == 0xDB) {
			while (s < e) {
				int wide = *s >> 4, id = *s & 15;
				if (id > 3 || wide > 1 || s + 1 + (64 << wide) > e) return false;
				s++;
				for (int i = 0; i < 64; i++, s += 1 + wide) d.q[id][i] = (uint16_t)(wide ? u16(s) : *s);
			}
		} else if (m == 0xC4 && !size_only) {
			while (s + 17 <= e) {
				int k = 0;
				for (int i = 1; i <= 16; i++) k += s[i];
				if ((*s & 0xEE) || k > 256 || s + 17 + k > e) return false;
				make_huff(*s >> 4 ? &d.ac[*s & 1] : &d.dc[*s & 1], s + 1, s + 17, k);
				s += 17 + k;
			}
		} else if (m == 0xDD && len >= 4) d.restart = u16(s);
		else if (m == 0xC0 || m == 0xC1) {
			if (len < 11 || s[0] != 8) return false;
			d.h = u16(s + 1); d.w = u16(s + 3); d.ncomp = s[5];
			if (!d.w || !d.h || (d.ncomp != 1 && d.ncomp != 3) || len < 8 + 3 * d.ncomp) return false;
			for (int i = 0; i < d.ncomp; i++) {
				Comp *c = &d.c[i];
				c->h = s[7 + i * 3] >> 4; c->v = s[7 + i * 3] & 15; c->tq = s[8 + i * 3] & 3;
				if (d.ncomp == 1) c->h = c->v = 1;
				if (c->h < 1 || c->h > 2 || c->v < 1 || c->v > 2 || c->h > d.c[0].h || c->v > d.c[0].v) return false;
			}
			sof = true;
			if (size_only) return true;
		} else if (m >= 0xC2 && m <= 0xCF && m != 0xC4 && m != 0xC8) return false;   // progressive and others
		else if (m == 0xDA) {
			if (!sof || len < 6 + 2 * d.ncomp || s[0] != d.ncomp) return false;
			for (int i = 0; i < d.ncomp; i++) { d.c[i].td = s[2 + i * 2] >> 4 & 1; d.c[i].ta = s[2 + i * 2] & 1; }
			for (int i = 0; i < 4; i++) {                    // videos may leave the usual tables out
				Huff *t = i < 2 ? &d.dc[i] : &d.ac[i - 2];
				const uint8_t *bits, *vals;
				if (t->set) continue;
				jpeg_std_table(i, &bits, &vals);
				make_huff(t, bits, vals, i < 2 ? 12 : 162);
			}
			d.p = e; d.end = end;
			return true;
		}
		p = e;
	}
	return false;
}

bool jpeg_size(const uint8_t *src, size_t n, int *w, int *h)
{
	if (!header(src, n, true)) return false;
	*w = d.w; *h = d.h;
	return true;
}

static void reset(void)
{
	d.bits = 0; d.nbits = d.over = 0; d.marker = false;
	for (int i = 0; i < 3; i++) d.c[i].dc = 0;
}

typedef struct { uint8_t *p[3]; int w, h; } Planes;

static void put_planes(const Planes *o, int px, int py, int w, int h, uint8_t pl[3][256], bool grey)
{
	static uint8_t luma[256], chroma[256];
	if (!luma[255]) for (int i = 0; i < 256; i++) {
		luma[i] = (uint8_t)(16 + (i * 219 + 127) / 255);
		chroma[i] = (uint8_t)(128 + ((i - 128) * 224 + (i < 128 ? -127 : 127)) / 255);
	}
	if (px + w > o->w) w = o->w - px;
	if (py + h > o->h) h = o->h - py;
	for (int y = 0; y < h; y++) {
		uint8_t *t = o->p[0] + (py + y) * o->w + px;
		for (int x = 0; x < w; x++) t[x] = luma[pl[0][y * 16 + x]];
	}
	for (int c = 1; c < 3; c++) {
		const int sx = d.c[c].h < d.c[0].h, sy = d.c[c].v < d.c[0].v;
		for (int y = 0; y < h; y += 2) {
			uint8_t *t = o->p[c] + (py + y) / 2 * (o->w / 2) + px / 2;
			const uint8_t *a = pl[c] + (y >> sy) * 16, *b = pl[c] + ((y + 1) >> sy) * 16;
			for (int x = 0; x < w; x += 2, t++) {
				if (grey) { *t = 128; continue; }
				if (sx && sy) { *t = chroma[a[x / 2]]; continue; }
				*t = chroma[(a[x >> sx] + a[(x + 1) >> sx] + b[x >> sx] + b[(x + 1) >> sx] + 2) >> 2];
			}
		}
	}
}

// Draws to c, or if that is NULL, writes to out.
static bool decode(const uint8_t *src, size_t n, int half, const Canvas *cv, const Planes *out, int px, int py)
{
	const Canvas c = cv ? *cv : (Canvas){ NULL, out->w, out->h };
	static uint8_t pl[3][256];
	int32_t b[64];
	if (half < 0) half = 0;
	if (half > 3) half = 3;
	if (!header(src, n, false)) return false;
	tables();
	const int H = d.c[0].h, V = d.c[0].v, bs = 8 >> half, mw = H * bs, mh = V * bs;
	const int cols = (d.w + H * 8 - 1) / (H * 8), rows = (d.h + V * 8 - 1) / (V * 8);
	const int ow = (d.w + (1 << half) - 1) >> half, oh = (d.h + (1 << half) - 1) >> half;
	int left = d.restart;
	reset();
	for (int my = 0; my < rows; my++) {
		if (py + my * mh >= c.h) break;
		for (int mx = 0; mx < cols; mx++) {
			if (d.restart && !left--) {
				while (d.p + 1 < d.end && !(d.p[0] == 0xFF && d.p[1] >= 0xD0 && d.p[1] <= 0xD7)) {
					if (d.p[0] == 0xFF && d.p[1] == 0xD9) return true;
					d.p++;
				}
				if (d.p + 1 >= d.end) return true;
				d.p += 2;
				reset();
				left = d.restart - 1;
			}
			if (d.over > 8) return true;       // the data ended early
			int x = px + mx * mw, y = py + my * mh;
			bool seen = x < c.w && x + mw > 0 && y + mh > 0;
			for (int i = 0; i < d.ncomp; i++)
				for (int v = 0; v < d.c[i].v; v++)
					for (int h = 0; h < d.c[i].h; h++) {
						memset(b, 0, sizeof b);
						int last = block(&d.c[i], b);
						if (seen) idct(b, last, half, pl[i] + v * bs * 16 + h * bs);
					}
			if (!seen) continue;
			int w = ow - mx * mw, hh = oh - my * mh;
			if (out) put_planes(out, x, y, w < mw ? w : mw, hh < mh ? hh : mh, pl, d.ncomp == 1);
			else put(c, x, y, w < mw ? w : mw, hh < mh ? hh : mh, pl, d.ncomp == 1);
		}
	}
	return true;
}

bool jpeg_draw(const uint8_t *src, size_t n, int half, Canvas c, int x, int y) { return decode(src, n, half, &c, NULL, x, y); }

bool jpeg_planes(const uint8_t *src, size_t n, uint8_t *y, uint8_t *u, uint8_t *v, int w, int h)
{
	const Planes o = { { y, u, v }, w, h };
	return decode(src, n, 0, NULL, &o, 0, 0);
}
