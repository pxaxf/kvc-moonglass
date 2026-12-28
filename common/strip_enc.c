// Transform and entropy coding are those of baseline JPEG (AAN transform, reciprocal
// quantiser, standard Huffman tables), without its file structure: no headers, no
// byte stuffing, one independent run of up to 15 blocks of 16x16 per strip, each with one
// bit in front that says which of two qualities it has.
#include "strip_enc.h"
#include "tables.h"
#include <string.h>
#ifdef __ARM_FEATURE_SIMD32
#include <arm_acle.h>
#endif

typedef struct { uint16_t code; uint8_t len; } Huff;
static Huff h_dc[2][12], h_ac[2][256];
static uint8_t zz_at[64];                   // natural position -> zigzag position
static const uint16_t aan[8] = {16384,22725,21407,19266,16384,12873,8867,4520};
#define QSHIFT 18

static void make_huff(const uint8_t *bits, const uint8_t *vals, Huff *out)
{
	unsigned code = 0, k = 0;
	for (int len = 1; len <= 16; len++, code <<= 1)
		for (int i = 0; i < bits[len - 1]; i++, code++, k++) out[vals[k]] = (Huff){ (uint16_t)code, (uint8_t)len };
}

void strip_init(void)
{
	for (int t = 0; t < 2; t++) { make_huff(dc_bits[t], dc_vals, h_dc[t]); make_huff(ac_bits[t], ac_vals[t], h_ac[t]); }
	for (int i = 0; i < 64; i++) zz_at[zigzag[i]] = (uint8_t)i;
}

void quant_set(Quant *q, int quality)
{
	q->quality = quality;
	for (int t = 0; t < 2; t++) for (int i = 0; i < 64; i++) {
		int n = zigzag[i];
		uint64_t div = (uint64_t)quant_step(t, n, quality) * 8 * aan[n >> 3] * aan[n & 7];   // Q28
		q->recip[t][i] = (uint32_t)((((uint64_t)1 << (28 + QSHIFT)) + div / 2) / div);
		q->zero[t][n] = (int32_t)(((1u << (QSHIFT - 1)) - 1) / q->recip[t][i]);   // largest that still becomes 0
	}
	// A block whose pixels differ this little from their mean has nothing but noise to code.
	for (int t = 0; t < 2; t++) {
		int least = 255;
		for (int i = 1; i < 64; i++) if (quant_step(t, i, quality) < least) least = quant_step(t, i, quality);
		q->flat[t] = 6 * least;
	}
	// quick look at two at once: values of -p..p-1, p a power of two, are surely 0
	for (int t = 0; t < 2; t++) for (int r = 0; r < 8; r++) {
		int32_t least = 32767;
		for (int x = 0; x < 8; x++) if (q->zero[t][r * 8 + x] < least) least = q->zero[t][r * 8 + x];
		uint32_t p = 1;
		while (p * 2 <= (uint32_t)least) p *= 2;
		if (least < 1) p = 0;
		q->add[t][r] = p | p << 16;
		q->mask[t][r] = p ? (0xFFFF & ~(2 * p - 1)) * 0x10001u : 0xFFFFFFFFu;
	}
}

// ---------------------------------------------------------------- bit output
typedef struct { uint8_t *p; uint32_t acc; int room; } Bits;      // room: free bits in acc

static inline void put(Bits *b, uint32_t v, int len)
{
	int r = b->room - len;
	if (r >= 0) { b->acc |= r == 32 ? 0 : v << r; b->room = r; return; }
	uint32_t w = __builtin_bswap32(b->acc | v >> -r);
	memcpy(b->p, &w, 4);
	b->p += 4;
	b->room = 32 + r;
	b->acc = v << b->room;
}
static inline int bit_len(uint32_t v) { return v ? 32 - __builtin_clz(v) : 0; }

// ----------------------------------------------------------------- transform
// Down the columns, two columns at a time: a word holds two neighbouring values.
#if defined(__ARM_FEATURE_SIMD32) && !defined(STRIP_PLAIN)
typedef int32_t V2;
#define ADD(a, b) ((V2)__sadd16(a, b))
#define SUB(a, b) ((V2)__ssub16(a, b))
static inline uint32_t add2(V2 a, uint32_t b) { return __uadd16((uint32_t)a, b); }
static inline int32_t dot(uint32_t a, uint32_t c) { return __smuad((int32_t)a, (int32_t)c); }
static inline uint32_t uxtb16_8(uint32_t a) { uint32_t r; __asm__("uxtb16 %0, %1, ror #8" : "=r"(r) : "r"(a)); return r; }
static inline V2 pack(int32_t lo, int32_t hi) { V2 r; __asm__("pkhbt %0, %1, %2, lsl #16" : "=r"(r) : "r"(lo), "r"(hi)); return r; }
static inline V2 low2(V2 a, V2 b)  { V2 r; __asm__("pkhbt %0, %1, %2, lsl #16" : "=r"(r) : "r"(a), "r"(b)); return r; }
static inline V2 high2(V2 a, V2 b) { V2 r; __asm__("pkhtb %0, %1, %2, asr #16" : "=r"(r) : "r"(b), "r"(a)); return r; }
static inline V2 mul(V2 a, int32_t c)                        // c: Q16
{
	int32_t lo, hi;
	__asm__("smulwb %0, %1, %2" : "=r"(lo) : "r"(c), "r"(a));
	__asm__("smulwt %0, %1, %2" : "=r"(hi) : "r"(c), "r"(a));
	return pack(lo, hi);
}
#else
typedef struct { int16_t l, h; } V2;
static inline V2 v2(int l, int h) { return (V2){ (int16_t)l, (int16_t)h }; }
static inline V2 ADD(V2 a, V2 b) { return v2(a.l + b.l, a.h + b.h); }
static inline V2 SUB(V2 a, V2 b) { return v2(a.l - b.l, a.h - b.h); }
static inline V2 low2(V2 a, V2 b)  { return v2(a.l, b.l); }
static inline V2 high2(V2 a, V2 b) { return v2(a.h, b.h); }
static inline uint32_t add2(V2 a, uint32_t b) { return ((uint16_t)a.l + b & 0xFFFF) | ((uint32_t)(uint16_t)a.h << 16) + (b & 0xFFFF0000u); }
static inline int32_t dot(uint32_t a, uint32_t c) { return (int16_t)a * (int16_t)c + (int16_t)(a >> 16) * (int16_t)(c >> 16); }
static inline V2 mul(V2 a, int32_t c) { return v2((int)((int64_t)a.l * c >> 16), (int)((int64_t)a.h * c >> 16)); }
#endif

// s: 8 rows of 4 pairs. The result is turned on its diagonal.
static void pass(const V2 *restrict s, V2 *restrict d)
{
	for (int k = 0; k < 4; k++, s++, d += 8) {
		V2 t0 = ADD(s[0], s[28]), t7 = SUB(s[0], s[28]), t1 = ADD(s[4], s[24]), t6 = SUB(s[4], s[24]);
		V2 t2 = ADD(s[8], s[20]), t5 = SUB(s[8], s[20]), t3 = ADD(s[12], s[16]), t4 = SUB(s[12], s[16]);
		V2 a0 = ADD(t0, t3), a3 = SUB(t0, t3), a1 = ADD(t1, t2), a2 = SUB(t1, t2);
		V2 o0 = ADD(a0, a1), o4 = SUB(a0, a1), z1 = mul(ADD(a2, a3), 46341);
		V2 o2 = ADD(a3, z1), o6 = SUB(a3, z1);
		a0 = ADD(t4, t5); a1 = ADD(t5, t6); a2 = ADD(t6, t7);
		V2 z5 = mul(SUB(a0, a2), 25080), z2 = ADD(mul(a0, 35468), z5), z4 = ADD(mul(a2, 85627), z5), z3 = mul(a1, 46341);
		V2 z11 = ADD(t7, z3), z13 = SUB(t7, z3);
		V2 o5 = ADD(z13, z2), o3 = SUB(z13, z2), o1 = ADD(z11, z4), o7 = SUB(z11, z4);
		d[0] = low2(o0, o1);  d[1] = low2(o2, o3);  d[2] = low2(o4, o5);  d[3] = low2(o6, o7);
		d[4] = high2(o0, o1); d[5] = high2(o2, o3); d[6] = high2(o4, o5); d[7] = high2(o6, o7);
	}
}

typedef union { V2 v[32]; int16_t s[64]; } Block;

static inline void code_dc(Bits *b, int32_t c, int tab, const Quant *q, int *last_dc)
{
	uint32_t mag = ((uint32_t)(c < 0 ? -c : c) * q->recip[tab][0] + (1u << (QSHIFT - 1))) >> QSHIFT;
	int dc = c < 0 ? -(int)mag : (int)mag, diff = dc - *last_dc;
	*last_dc = dc;
	int n = bit_len((uint32_t)(diff < 0 ? -diff : diff));
	put(b, h_dc[tab][n].code, h_dc[tab][n].len);
	if (n) put(b, (uint32_t)(diff < 0 ? diff - 1 : diff) & ((1u << n) - 1), n);
}

static void code_block(Bits *b, Block *in, int tab, const Quant *q, int *last_dc)
{
	Block mid, out;
	pass(in->v, mid.v);
	pass(mid.v, out.v);                   // upright again after two turns
	const int16_t *blk = out.s;
	const uint32_t *rq = q->recip[tab];
	const int32_t *zt = q->zero[tab];
	const Huff *hac = h_ac[tab];

	int32_t c;
	uint32_t mag;
	int n;
	code_dc(b, blk[0], tab, q, last_dc);

	// which ones are not zero, as bits in zigzag order (the first is the top bit)
	uint32_t some[2] = { 0, 0 };
	const V2 *w = out.v;
	for (int r = 0; r < 8; r++) {
		const uint32_t add = q->add[tab][r], mask = q->mask[tab][r];
		for (int x = r * 8; x < r * 8 + 8; x += 2, w++) {
			if (!(add2(*w, add) & mask)) continue;
			if ((uint32_t)(blk[x] + zt[x]) > (uint32_t)(2 * zt[x])) some[zz_at[x] >> 5] |= 0x80000000u >> (zz_at[x] & 31);
			if ((uint32_t)(blk[x + 1] + zt[x + 1]) > (uint32_t)(2 * zt[x + 1])) some[zz_at[x + 1] >> 5] |= 0x80000000u >> (zz_at[x + 1] & 31);
		}
	}
	some[0] &= 0x7FFFFFFFu;
	int prev = 0;
	for (int half = 0; half < 2; half++) for (uint32_t m = some[half]; m; ) {
		int i = __builtin_clz(m);
		m &= ~(0x80000000u >> i);
		i += half << 5;
		c = blk[zigzag[i]];
		mag = ((uint32_t)(c < 0 ? -c : c) * rq[i] + (1u << (QSHIFT - 1))) >> QSHIFT;
		if (mag > 1023) mag = 1023;
		int run = i - prev - 1;
		prev = i;
		while (run > 15) { put(b, hac[0xF0].code, hac[0xF0].len); run -= 16; }
		n = bit_len(mag);
		const Huff *h = &hac[run << 4 | n];
		put(b, (uint32_t)h->code << n | (c < 0 ? ~mag & ((1u << n) - 1) : mag), h->len + n);
	}
	if (prev < 63) put(b, hac[0].code, hac[0].len);
}

// ------------------------------------------------------- pixels -> Y, Cb, Cr
// A pixel as blue | red << 16, and green, in the format's own number of bits; the
// factors below bring them to 0..255 on the way.
static inline uint32_t rb_of(uint32_t v, int fmt)
{
	switch (fmt) {
#if defined(__ARM_FEATURE_SIMD32) && !defined(STRIP_PLAIN)
	case 0:  return uxtb16_8(v);
	case 1:  return __uxtb16(v);
#else
	case 0:  return v >> 8 & 0xFF00FF;
	case 1:  return v & 0xFF00FF;
#endif
	case 2:  return (v & 31) | v >> 11 << 16;
	case 3:  return (v >> 1 & 31) | v >> 11 << 16;
	default: return (v >> 4 & 15) | v >> 12 << 16;
	}
}
static inline int g_of(uint32_t v, int fmt)
{
	switch (fmt) {
	case 0:  return (int)(uint8_t)(v >> 16);
	case 1:  return (int)(uint8_t)(v >> 8);
	case 2:  return (int)(v >> 5 & 63);
	case 3:  return (int)(v >> 6 & 31);
	default: return (int)(v >> 8 & 15);
	}
}
static inline uint32_t raw(const uint8_t *p, int fmt)
{
	uint32_t v = 0;
	if (fmt < 2) memcpy(&v, p, 4); else v = *(const uint16_t *)p;     // three bytes: the fourth belongs to the next
	return v;
}
typedef struct { uint32_t y_rb, cb_rb, cr_rb; int y_g, cb_g, cr_g; } Mix;
#define RB(b, r) ((uint32_t)(uint16_t)(int16_t)(b) | (uint32_t)(uint16_t)(int16_t)(r) << 16)
static inline Mix mix_of(int fmt)
{
	switch (fmt) {
	case 0: case 1: return (Mix){ RB(29, 77), RB(128, -43), RB(-21, 128), 150, -85, -107 };
	case 2:  return (Mix){ RB(239, 633), RB(1053, -354), RB(-173, 1053), 607, -344, -433 };
	case 3:  return (Mix){ RB(239, 633), RB(1053, -354), RB(-173, 1053), 1234, -699, -880 };
	default: return (Mix){ RB(493, 1309), RB(2176, -731), RB(-357, 2176), 2550, -1445, -1819 };
	}
}
static inline uint8_t clamp8(int v)
{
#if defined(__ARM_FEATURE_SAT)
	return (uint8_t)__usat(v, 8);
#else
	return (uint8_t)(v < 0 ? 0 : v > 255 ? 255 : v);
#endif
}
#define LUMA(rb, g, sh) (uint8_t)((dot(rb, k.y_rb) + (g) * k.y_g + (1 << (sh) >> 1)) >> (sh))
#define CHROMA(rb, g, sh) cb[i] = clamp8((dot(rb, k.cb_rb) + (g) * k.cb_g + (257 << (sh) >> 1)) >> (sh)), \
                          cr[i] = clamp8((dot(rb, k.cr_rb) + (g) * k.cr_g + (257 << (sh) >> 1)) >> (sh))

static inline __attribute__((always_inline)) void load_full(BlockWork *w, const uint8_t *px, int fmt, int bpp, int col)
{
	const Mix k = mix_of(fmt);
	uint8_t *y = w->y, *cb = w->cb, *cr = w->cr;
	for (int r = 0; r < 16; r += 2, px += 2 * col, y += 32, cb += 8, cr += 8) {
		const uint8_t *a = px, *b = px + col;
		for (int i = 0; i < 8; i++, a += 2 * bpp, b += 2 * bpp) {
			uint32_t v = raw(a, fmt), c = rb_of(v, fmt), rb = c; int e = g_of(v, fmt), g = e;
			y[2 * i] = LUMA(c, e, 8);
			v = raw(a + bpp, fmt); c = rb_of(v, fmt); e = g_of(v, fmt); rb += c; g += e;
			y[2 * i + 1] = LUMA(c, e, 8);
			v = raw(b, fmt); c = rb_of(v, fmt); e = g_of(v, fmt); rb += c; g += e;
			y[16 + 2 * i] = LUMA(c, e, 8);
			v = raw(b + bpp, fmt); c = rb_of(v, fmt); e = g_of(v, fmt); rb += c; g += e;
			y[17 + 2 * i] = LUMA(c, e, 8);
			CHROMA(rb, g, 10);
		}
	}
}
// Each 2x2 becomes one pixel. high, wide: how much of the 32x32 exists; the rest repeats the edge.
static inline __attribute__((always_inline)) void load_half(BlockWork *w, const uint8_t *px, int fmt, int bpp, int col, int high, int wide)
{
	const Mix k = mix_of(fmt);
	for (int r = 0; r < 8; r++) {
		const uint8_t *line = px + 4 * (r < high / 4 ? r : high / 4 - 1) * col;
		uint8_t *y = w->y + r * 32, *cb = w->cb + r * 8, *cr = w->cr + r * 8;
		for (int i = 0; i < 8; i++) {
			const uint8_t *a = line + 4 * (i < wide / 4 ? i : wide / 4 - 1) * bpp;
			uint32_t all = 0; int allg = 0;
			for (int n = 0; n < 4; n++) {
				const uint8_t *p = a + (n >> 1) * 2 * col + (n & 1) * 2 * bpp;
				uint32_t e = raw(p, fmt), f = raw(p + bpp, fmt), h = raw(p + col, fmt), j = raw(p + col + bpp, fmt);
				uint32_t rb = rb_of(e, fmt) + rb_of(f, fmt) + rb_of(h, fmt) + rb_of(j, fmt);
				int g = g_of(e, fmt) + g_of(f, fmt) + g_of(h, fmt) + g_of(j, fmt);
				y[(n >> 1) * 16 + 2 * i + (n & 1)] = LUMA(rb, g, 10);
				all += rb; allg += g;
			}
			CHROMA(all, allg, 12);
		}
	}
}
static inline void load(BlockWork *w, const uint8_t *px, int fmt, int col, bool half, int high, int wide)
{
#define ONE(F, B) if (half) load_half(w, px, F, B, col, high, wide); else load_full(w, px, F, B, col); break
	switch (fmt) {
	case 0:  ONE(0, 4);
	case 1:  ONE(1, 3);
	case 2:  ONE(2, 2);
	case 3:  ONE(3, 2);
	default: ONE(4, 2);
	}
#undef ONE
}

// Sum of the 64 pixels, and how far they are from their mean altogether.
static inline int spread(const uint8_t *p, int pitch, int *sum)
{
	uint32_t s = 0, d = 0;
#if defined(__ARM_FEATURE_SIMD32) && !defined(STRIP_PLAIN)
	const uint8_t *q = p;
	for (int r = 0; r < 8; r++, q += pitch) { const uint32_t *w = (const uint32_t *)q; s = __usada8(w[0], 0, s); s = __usada8(w[1], 0, s); }
	const uint32_t m = ((s + 32) >> 6) * 0x01010101u;
	for (int r = 0; r < 8; r++, p += pitch) { const uint32_t *w = (const uint32_t *)p; d = __usada8(w[0], m, d); d = __usada8(w[1], m, d); }
#else
	for (int r = 0; r < 8; r++) for (int i = 0; i < 8; i++) s += p[r * pitch + i];
	const int m = (int)((s + 32) >> 6);
	for (int r = 0; r < 8; r++) for (int i = 0; i < 8; i++) d += (uint32_t)(p[r * pitch + i] > m ? p[r * pitch + i] - m : m - p[r * pitch + i]);
#endif
	*sum = (int)s;
	return (int)d;
}

static inline void fetch(Block *b, const uint8_t *p, int pitch)
{
	int16_t *d = b->s;
	for (int r = 0; r < 8; r++, p += pitch, d += 8) {
#if defined(__ARM_FEATURE_SIMD32) && !defined(STRIP_PLAIN)
		uint32_t lo = *(const uint32_t *)p, hi = *(const uint32_t *)(p + 4);
		uint32_t e = __uxtb16(lo), o = uxtb16_8(lo), f = __uxtb16(hi), g = uxtb16_8(hi);
		int32_t *v = (int32_t *)d;
		const int32_t k = 0x00800080;
		v[0] = SUB(low2((V2)e, (V2)o), k); v[1] = SUB(high2((V2)e, (V2)o), k);
		v[2] = SUB(low2((V2)f, (V2)g), k); v[3] = SUB(high2((V2)f, (V2)g), k);
#else
		for (int i = 0; i < 8; i++) d[i] = (int16_t)(p[i] - 128);
#endif
	}
}

static void one(Bits *b, const uint8_t *p, int pitch, int tab, const Quant *q, int *dc)
{
	int sum;
	if (spread(p, pitch, &sum) < q->flat[tab]) {
		code_dc(b, sum - 8192, tab, q, dc);
		put(b, h_ac[tab][0].code, h_ac[tab][0].len);
		return;
	}
	Block k;
	fetch(&k, p, pitch);
	code_block(b, &k, tab, q, dc);
}

#define BLOCK_ROOM 1300          // six blocks, 64 coefficients of at most 26 bits each

size_t strip_encode(BlockWork *w, const uint8_t *px, int fmt, int stride, int step, int cols, bool half,
                    uint32_t main, uint32_t fine, const Quant *q, const Quant *qf, uint8_t *dst, size_t cap)
{
	static const uint8_t bpps[5] = { 4, 3, 2, 2, 2 };
	const int col = stride * step, n = half ? 8 : 15, along = (half ? 32 : 16) * bpps[fmt];
	Bits b = { dst, 0, 32 };
	int dc[2][3] = { { 0, 0, 0 }, { 0, 0, 0 } };         // each quality has its own steps, so its own memory
	for (int m = 0; m < n; m++, px += along) {
		if (!((main | fine) >> m & 1)) continue;
		if ((size_t)(b.p - dst) + BLOCK_ROOM > cap) return 0;
		const int f = fine >> m & 1;
		const Quant *u = f ? qf : q;
		put(&b, (uint32_t)f, 1);
		load(w, px, fmt, col, half, cols, half && m == 7 ? 16 : 32);
		one(&b, w->y, 16, 0, u, &dc[f][0]);
		one(&b, w->y + 8, 16, 0, u, &dc[f][0]);
		one(&b, w->y + 128, 16, 0, u, &dc[f][0]);
		one(&b, w->y + 136, 16, 0, u, &dc[f][0]);
		one(&b, w->cb, 8, 1, u, &dc[f][1]);
		one(&b, w->cr, 8, 1, u, &dc[f][2]);
	}
	uint32_t acc = b.acc;
	for (int used = 32 - b.room; used > 0; used -= 8, acc <<= 8) *b.p++ = (uint8_t)(acc >> 24);
	return (size_t)(b.p - dst);
}

void strip_hash(const uint8_t *px, int bpp, int stride, int step, int cols, bool half, uint32_t *out)
{
	const int n = half ? 8 : 15, words = (half ? 32 : 16) * bpp / 4;
	uint32_t k = 0x01000193u;
	__asm__("" : "+r"(k));                         // or the compiler makes shifts and additions of it
	for (int m = 0; m < n; m++) out[m] = 0x811C9DC5u;
	for (int c = 0; c < cols; c++, px += stride * step) {
		const uint32_t *p = (const uint32_t *)px;
		for (int m = 0; m < n; m++) {
			uint32_t h = out[m];
			for (int i = half && m == 7 ? words / 2 : words; i > 0; i -= 4, p += 4) {
				h = h * k + p[0]; h = h * k + p[1];
				h = h * k + p[2]; h = h * k + p[3];
			}
			out[m] = h;
		}
	}
	for (int m = 0; m < n; m++) if (!out[m]) out[m] = 1;  // 0 means: not known
}
