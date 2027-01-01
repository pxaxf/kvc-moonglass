// Baseline JPEG encoder for packed YUYV camera frames, 4:2:0 output.
//
// The 3DS camera can deliver YUYV directly, so there is no colour conversion:
// samples go straight into the DCT (AAN algorithm, integer), then through a
// reciprocal-multiply quantiser and the standard Huffman tables of ITU-T T.81.
#include "jpeg.h"
#include "stamp.h"
#include <string.h>

static const uint8_t zigzag[64] = {
	 0, 1, 8,16, 9, 2, 3,10,17,24,32,25,18,11, 4, 5,
	12,19,26,33,40,48,41,34,27,20,13, 6, 7,14,21,28,
	35,42,49,56,57,50,43,36,29,22,15,23,30,37,44,51,
	58,59,52,45,38,31,39,46,53,60,61,54,47,55,62,63
};

static const uint8_t std_lum_q[64] = {
	16,11,10,16, 24, 40, 51, 61, 12,12,14,19, 26, 58, 60, 55,
	14,13,16,24, 40, 57, 69, 56, 14,17,22,29, 51, 87, 80, 62,
	18,22,37,56, 68,109,103, 77, 24,35,55,64, 81,104,113, 92,
	49,64,78,87,103,121,120,101, 72,92,95,98,112,100,103, 99
};
static const uint8_t std_chr_q[64] = {
	17,18,24,47,99,99,99,99, 18,21,26,66,99,99,99,99,
	24,26,56,99,99,99,99,99, 47,66,99,99,99,99,99,99,
	99,99,99,99,99,99,99,99, 99,99,99,99,99,99,99,99,
	99,99,99,99,99,99,99,99, 99,99,99,99,99,99,99,99
};

static const uint8_t dc_lum_bits[16] = {0,1,5,1,1,1,1,1,1,0,0,0,0,0,0,0};
static const uint8_t dc_chr_bits[16] = {0,3,1,1,1,1,1,1,1,1,1,0,0,0,0,0};
static const uint8_t dc_vals[12] = {0,1,2,3,4,5,6,7,8,9,10,11};

static const uint8_t ac_lum_bits[16] = {0,2,1,3,3,2,4,3,5,5,4,4,0,0,1,0x7d};
static const uint8_t ac_lum_vals[162] = {
	0x01,0x02,0x03,0x00,0x04,0x11,0x05,0x12,0x21,0x31,0x41,0x06,0x13,0x51,0x61,0x07,
	0x22,0x71,0x14,0x32,0x81,0x91,0xa1,0x08,0x23,0x42,0xb1,0xc1,0x15,0x52,0xd1,0xf0,
	0x24,0x33,0x62,0x72,0x82,0x09,0x0a,0x16,0x17,0x18,0x19,0x1a,0x25,0x26,0x27,0x28,
	0x29,0x2a,0x34,0x35,0x36,0x37,0x38,0x39,0x3a,0x43,0x44,0x45,0x46,0x47,0x48,0x49,
	0x4a,0x53,0x54,0x55,0x56,0x57,0x58,0x59,0x5a,0x63,0x64,0x65,0x66,0x67,0x68,0x69,
	0x6a,0x73,0x74,0x75,0x76,0x77,0x78,0x79,0x7a,0x83,0x84,0x85,0x86,0x87,0x88,0x89,
	0x8a,0x92,0x93,0x94,0x95,0x96,0x97,0x98,0x99,0x9a,0xa2,0xa3,0xa4,0xa5,0xa6,0xa7,
	0xa8,0xa9,0xaa,0xb2,0xb3,0xb4,0xb5,0xb6,0xb7,0xb8,0xb9,0xba,0xc2,0xc3,0xc4,0xc5,
	0xc6,0xc7,0xc8,0xc9,0xca,0xd2,0xd3,0xd4,0xd5,0xd6,0xd7,0xd8,0xd9,0xda,0xe1,0xe2,
	0xe3,0xe4,0xe5,0xe6,0xe7,0xe8,0xe9,0xea,0xf1,0xf2,0xf3,0xf4,0xf5,0xf6,0xf7,0xf8,
	0xf9,0xfa
};
static const uint8_t ac_chr_bits[16] = {0,2,1,2,4,4,3,4,7,5,4,4,0,1,2,0x77};
static const uint8_t ac_chr_vals[162] = {
	0x00,0x01,0x02,0x03,0x11,0x04,0x05,0x21,0x31,0x06,0x12,0x41,0x51,0x07,0x61,0x71,
	0x13,0x22,0x32,0x81,0x08,0x14,0x42,0x91,0xa1,0xb1,0xc1,0x09,0x23,0x33,0x52,0xf0,
	0x15,0x62,0x72,0xd1,0x0a,0x16,0x24,0x34,0xe1,0x25,0xf1,0x17,0x18,0x19,0x1a,0x26,
	0x27,0x28,0x29,0x2a,0x35,0x36,0x37,0x38,0x39,0x3a,0x43,0x44,0x45,0x46,0x47,0x48,
	0x49,0x4a,0x53,0x54,0x55,0x56,0x57,0x58,0x59,0x5a,0x63,0x64,0x65,0x66,0x67,0x68,
	0x69,0x6a,0x73,0x74,0x75,0x76,0x77,0x78,0x79,0x7a,0x82,0x83,0x84,0x85,0x86,0x87,
	0x88,0x89,0x8a,0x92,0x93,0x94,0x95,0x96,0x97,0x98,0x99,0x9a,0xa2,0xa3,0xa4,0xa5,
	0xa6,0xa7,0xa8,0xa9,0xaa,0xb2,0xb3,0xb4,0xb5,0xb6,0xb7,0xb8,0xb9,0xba,0xc2,0xc3,
	0xc4,0xc5,0xc6,0xc7,0xc8,0xc9,0xca,0xd2,0xd3,0xd4,0xd5,0xd6,0xd7,0xd8,0xd9,0xda,
	0xe2,0xe3,0xe4,0xe5,0xe6,0xe7,0xe8,0xe9,0xea,0xf2,0xf3,0xf4,0xf5,0xf6,0xf7,0xf8,
	0xf9,0xfa
};

// AAN scale factors, 14-bit fixed point: cos(k*pi/16)*sqrt(2), k=1..7, first = 1.
static const uint16_t aan[8] = {16384,22725,21407,19266,16384,12873,8867,4520};

#define QSHIFT 18
typedef struct { uint16_t code; uint8_t len; } Huff;

static uint8_t  q_out[2][64];     // tables for the file header, zigzag order
static uint32_t q_recip[2][64];   // reciprocals, zigzag order
static int32_t  q_zero[2][64];    // largest magnitude that still rounds to zero
static Huff     h_dc[2][12], h_ac[2][256];

static void make_huff(const uint8_t *bits, const uint8_t *vals, Huff *out)
{
	unsigned code = 0, k = 0;
	for (int len = 1; len <= 16; len++, code <<= 1)
		for (int i = 0; i < bits[len - 1]; i++, code++, k++) {
			out[vals[k]].code = (uint16_t)code;
			out[vals[k]].len  = (uint8_t)len;
		}
}

void jpeg_init(int quality)
{
	if (quality < 1) quality = 1;
	if (quality > 100) quality = 100;
	int scale = quality < 50 ? 5000 / quality : 200 - quality * 2;

	for (int t = 0; t < 2; t++) {
		const uint8_t *base = t ? std_chr_q : std_lum_q;
		for (int i = 0; i < 64; i++) {
			int n = zigzag[i];
			int q = (base[n] * scale + 50) / 100;
			if (q < 1) q = 1;
			if (q > 255) q = 255;
			q_out[t][i] = (uint8_t)q;
			// DCT output is scaled by 8 * aan[row] * aan[col]
			uint64_t div = (uint64_t)q * 8 * aan[n >> 3] * aan[n & 7]; // Q28
			q_recip[t][i] = (uint32_t)((((uint64_t)1 << (28 + QSHIFT)) + div / 2) / div);
			q_zero[t][i] = (int32_t)(((1u << (QSHIFT - 1)) - 1) / q_recip[t][i]);
		}
	}
	make_huff(dc_lum_bits, dc_vals, h_dc[0]);
	make_huff(dc_chr_bits, dc_vals, h_dc[1]);
	make_huff(ac_lum_bits, ac_lum_vals, h_ac[0]);
	make_huff(ac_chr_bits, ac_chr_vals, h_ac[1]);
}

// ---------------------------------------------------------------- bit output
typedef struct { uint8_t *p; uint32_t acc; int n; } Bits;

static inline void put_bits(Bits *b, uint32_t v, int len)
{
	b->acc = (b->acc << len) | v;
	b->n += len;
	while (b->n >= 8) {
		uint8_t c = (uint8_t)(b->acc >> (b->n - 8));
		*b->p++ = c;
		if (c == 0xFF) *b->p++ = 0;
		b->n -= 8;
	}
}

static inline int bit_len(uint32_t v) { return v ? 32 - __builtin_clz(v) : 0; }

// ----------------------------------------------------------------------- DCT
#define MUL(v, c) (((v) * (c)) >> 8)
#define C_0_382  98
#define C_0_541 139
#define C_0_707 181
#define C_1_306 334

static inline void dct1d(int32_t *d, int s)
{
	int32_t t0 = d[0*s] + d[7*s], t7 = d[0*s] - d[7*s];
	int32_t t1 = d[1*s] + d[6*s], t6 = d[1*s] - d[6*s];
	int32_t t2 = d[2*s] + d[5*s], t5 = d[2*s] - d[5*s];
	int32_t t3 = d[3*s] + d[4*s], t4 = d[3*s] - d[4*s];

	int32_t a0 = t0 + t3, a3 = t0 - t3, a1 = t1 + t2, a2 = t1 - t2;
	d[0*s] = a0 + a1;
	d[4*s] = a0 - a1;
	int32_t z1 = MUL(a2 + a3, C_0_707);
	d[2*s] = a3 + z1;
	d[6*s] = a3 - z1;

	a0 = t4 + t5; a1 = t5 + t6; a2 = t6 + t7;
	int32_t z5 = MUL(a0 - a2, C_0_382);
	int32_t z2 = MUL(a0, C_0_541) + z5;
	int32_t z4 = MUL(a2, C_1_306) + z5;
	int32_t z3 = MUL(a1, C_0_707);
	int32_t z11 = t7 + z3, z13 = t7 - z3;
	d[5*s] = z13 + z2;
	d[3*s] = z13 - z2;
	d[1*s] = z11 + z4;
	d[7*s] = z11 - z4;
}

static void encode_block(Bits *b, int32_t *blk, int tab, int *last_dc)
{
	for (int i = 0; i < 8; i++) dct1d(blk + i * 8, 1);
	for (int i = 0; i < 8; i++) dct1d(blk + i, 8);

	const uint32_t *rq = q_recip[tab];
	const Huff *hac = h_ac[tab];

	int32_t c = blk[0];
	int32_t dc = c < 0 ? -(int32_t)(((uint32_t)-c * rq[0] + (1u << (QSHIFT - 1))) >> QSHIFT)
	                   :  (int32_t)(((uint32_t) c * rq[0] + (1u << (QSHIFT - 1))) >> QSHIFT);
	int32_t diff = dc - *last_dc;
	*last_dc = dc;
	int n = bit_len(diff < 0 ? -diff : diff);
	put_bits(b, h_dc[tab][n].code, h_dc[tab][n].len);
	if (n) put_bits(b, (uint32_t)(diff < 0 ? diff - 1 : diff) & ((1u << n) - 1), n);

	// most high frequencies are zero: find the last one that is not
	const int32_t *zt = q_zero[tab];
	int last = 63;
	while (last > 0 && (uint32_t)(blk[zigzag[last]] + zt[last]) <= (uint32_t)(2 * zt[last])) last--;

	int run = 0;
	for (int i = 1; i <= last; i++) {
		c = blk[zigzag[i]];
		if ((uint32_t)(c + zt[i]) <= (uint32_t)(2 * zt[i])) { run++; continue; }
		uint32_t mag = ((uint32_t)(c < 0 ? -c : c) * rq[i] + (1u << (QSHIFT - 1))) >> QSHIFT;
		if (mag > 1023) mag = 1023;
		while (run > 15) { put_bits(b, hac[0xF0].code, hac[0xF0].len); run -= 16; }
		n = bit_len(mag);
		const Huff *h = &hac[(run << 4) | n];
		put_bits(b, h->code, h->len);
		put_bits(b, c < 0 ? (~mag & ((1u << n) - 1)) : mag, n);
		run = 0;
	}
	if (last < 63) put_bits(b, hac[0].code, hac[0].len);
}

// -------------------------------------------------------------------- header
static uint8_t *put_dht(uint8_t *p, int id, const uint8_t *bits, const uint8_t *vals, int n)
{
	*p++ = 0xFF; *p++ = 0xC4; *p++ = 0; *p++ = (uint8_t)(19 + n); *p++ = (uint8_t)id;
	memcpy(p, bits, 16); p += 16;
	memcpy(p, vals, n);  return p + n;
}

static Stamp stamp;
static bool  stamped;
void jpeg_set_stamp(const Stamp *s) { stamped = s != NULL; if (s) stamp = *s; }

void jpeg_std_table(int id, const uint8_t **bits, const uint8_t **vals)
{
	*bits = id == 0 ? dc_lum_bits : id == 1 ? dc_chr_bits : id == 2 ? ac_lum_bits : ac_chr_bits;
	*vals = id < 2 ? dc_vals : id == 2 ? ac_lum_vals : ac_chr_vals;
}

static uint8_t *put_header(uint8_t *p, int w, int h)
{
	static const uint8_t app0[] = {0xFF,0xD8, 0xFF,0xE0,0,16,'J','F','I','F',0,1,1,0,0,1,0,1,0,0};
	static const uint8_t avi1[] = {0xFF,0xD8, 0xFF,0xE0,0,16,'A','V','I','1',0,0,0,0,0,0,0,0,0,0};
	memcpy(p, stamped ? avi1 : app0, sizeof app0); p += sizeof app0;
	if (stamped) { exif_build(p, &stamp, w, h); p += EXIF_SIZE; }
	for (int t = 0; t < 2; t++) {
		*p++ = 0xFF; *p++ = 0xDB; *p++ = 0; *p++ = 67; *p++ = (uint8_t)t;
		memcpy(p, q_out[t], 64); p += 64;
	}
	const uint8_t sof[] = {0xFF,0xC0,0,17,8,(uint8_t)(h>>8),(uint8_t)h,(uint8_t)(w>>8),(uint8_t)w,
	                       3, 1,0x22,0, 2,0x11,1, 3,0x11,1};
	memcpy(p, sof, sizeof sof); p += sizeof sof;
	p = put_dht(p, 0x00, dc_lum_bits, dc_vals, 12);
	p = put_dht(p, 0x10, ac_lum_bits, ac_lum_vals, 162);
	p = put_dht(p, 0x01, dc_chr_bits, dc_vals, 12);
	p = put_dht(p, 0x11, ac_chr_bits, ac_chr_vals, 162);
	static const uint8_t sos[] = {0xFF,0xDA,0,12,3,1,0x00,2,0x11,3,0x11,0,63,0};
	memcpy(p, sos, sizeof sos);
	return p + sizeof sos;
}

#define HEADER_ROOM (700 + EXIF_SIZE)
#define MCU_ROOM    2600   // more than six worst-case blocks incl. byte stuffing

static struct { Bits b; const uint8_t *limit; uint8_t *start; int dc[3]; int width; int ok; } js;

void jpeg_begin(int width, int height, uint8_t *dst, size_t cap)
{
	memset(&js, 0, sizeof js);
	js.width = (width + 15) & ~15;         // whatever lies beyond the real width is cut off by the reader
	js.start = dst;
	if (cap < HEADER_ROOM + MCU_ROOM) return;
	js.b.p = put_header(dst, width, height);
	js.limit = dst + cap - MCU_ROOM;
	js.ok = 1;
}

void jpeg_strip(const uint8_t *src)
{
	int32_t y0[64], y1[64], y2[64], y3[64], cb[64], cr[64];
	const int stride = js.width * 2;
	if (!js.ok) return;
	Bits b = js.b;
	for (int mx = 0; mx < js.width; mx += 16) {
		if (b.p > js.limit) { js.ok = 0; return; }
		const uint8_t *s = src + mx * 2;
		for (int r = 0; r < 64; r += 8, s += stride * 2) {
			const uint8_t *t = s + stride;
			// two picture rows make one row of colour; rows 0-7 fill the upper blocks
			int32_t *l = r < 32 ? y0 + r * 2 : y2 + (r - 32) * 2, *m = r < 32 ? y1 + r * 2 : y3 + (r - 32) * 2;
			for (int i = 0; i < 4; i++) {
				const uint8_t *a = s + i * 4, *c = a + 16, *d = t + i * 4, *e = d + 16;
				l[i*2] = a[0] - 128; l[i*2 + 1] = a[2] - 128; l[i*2 + 8] = d[0] - 128; l[i*2 + 9] = d[2] - 128;
				m[i*2] = c[0] - 128; m[i*2 + 1] = c[2] - 128; m[i*2 + 8] = e[0] - 128; m[i*2 + 9] = e[2] - 128;
				cb[r + i]     = ((a[1] + d[1]) >> 1) - 128;
				cr[r + i]     = ((a[3] + d[3]) >> 1) - 128;
				cb[r + i + 4] = ((c[1] + e[1]) >> 1) - 128;
				cr[r + i + 4] = ((c[3] + e[3]) >> 1) - 128;
			}
		}
		encode_block(&b, y0, 0, &js.dc[0]);
		encode_block(&b, y1, 0, &js.dc[0]);
		encode_block(&b, y2, 0, &js.dc[0]);
		encode_block(&b, y3, 0, &js.dc[0]);
		encode_block(&b, cb, 1, &js.dc[1]);
		encode_block(&b, cr, 1, &js.dc[2]);
	}
	js.b = b;
}

size_t jpeg_end(void)
{
	if (!js.ok) return 0;
	Bits *b = &js.b;
	if (b->n) put_bits(b, (1u << (8 - b->n)) - 1, 8 - b->n);
	*b->p++ = 0xFF; *b->p++ = 0xD9;
	return (size_t)(b->p - js.start);
}

size_t jpeg_encode_yuyv(const uint8_t *src, int width, int height, uint8_t *dst, size_t cap)
{
	jpeg_begin(width, height, dst, cap);
	for (int y = 0; y < height; y += 16) jpeg_strip(src + y * width * 2);
	return jpeg_end();
}
