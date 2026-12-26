#include "seal.h"
#include <string.h>

static uint32_t r32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }
static void     w32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24); }

#define ROL(v, n) ((v) << (n) | (v) >> (32 - (n)))
#define QR(a, b, c, d) \
	a += b; d ^= a; d = ROL(d, 16); c += d; b ^= c; b = ROL(b, 12); \
	a += b; d ^= a; d = ROL(d, 8);  c += d; b ^= c; b = ROL(b, 7);

static void chacha(const uint32_t s[16], uint32_t o[16])
{
	uint32_t x[16];
	memcpy(x, s, sizeof x);
	for (int i = 0; i < 10; i++) {
		QR(x[0], x[4], x[8],  x[12]) QR(x[1], x[5], x[9],  x[13]) QR(x[2], x[6], x[10], x[14]) QR(x[3], x[7], x[11], x[15])
		QR(x[0], x[5], x[10], x[15]) QR(x[1], x[6], x[11], x[12]) QR(x[2], x[7], x[8],  x[13]) QR(x[3], x[4], x[9],  x[14])
	}
	for (int i = 0; i < 16; i++) o[i] = x[i] + s[i];
}

static void setup(uint32_t s[16], const uint8_t *key, uint32_t kind, uint32_t number)
{
	s[0] = 0x61707865; s[1] = 0x3320646e; s[2] = 0x79622d32; s[3] = 0x6b206574;
	for (int i = 0; i < 8; i++) s[4 + i] = r32(key + i * 4);
	s[12] = 0; s[13] = kind; s[14] = number; s[15] = 0;
}

static void crypt(uint32_t s[16], uint8_t *p, size_t n)    // s[12] is the block counter
{
	uint32_t k[16];
	for (; n >= 64; n -= 64, p += 64, s[12]++) {
		uint32_t w[16];
		chacha(s, k);
		memcpy(w, p, 64);                                  // all machines here are little endian
		for (int i = 0; i < 16; i++) w[i] ^= k[i];
		memcpy(p, w, 64);
	}
	if (n) {
		uint8_t b[64];
		chacha(s, k);
		memcpy(b, k, 64);
		for (size_t i = 0; i < n; i++) p[i] ^= b[i];
	}
}

// Poly1305 with 26-bit limbs
typedef struct { uint32_t r[5], h[5], pad[4]; } Poly;

static void poly_start(Poly *p, const uint8_t k[32])
{
	p->r[0] = r32(k) & 0x3ffffff;             p->r[1] = r32(k + 3) >> 2 & 0x3ffff03;
	p->r[2] = r32(k + 6) >> 4 & 0x3ffc0ff;    p->r[3] = r32(k + 9) >> 6 & 0x3f03fff;
	p->r[4] = r32(k + 12) >> 8 & 0x00fffff;
	memset(p->h, 0, sizeof p->h);
	for (int i = 0; i < 4; i++) p->pad[i] = r32(k + 16 + i * 4);
}

static void poly_blocks(Poly *p, const uint8_t *m, size_t n)       // n: a multiple of 16
{
	const uint32_t r0 = p->r[0], r1 = p->r[1], r2 = p->r[2], r3 = p->r[3], r4 = p->r[4];
	const uint32_t s1 = r1 * 5, s2 = r2 * 5, s3 = r3 * 5, s4 = r4 * 5;
	uint32_t h0 = p->h[0], h1 = p->h[1], h2 = p->h[2], h3 = p->h[3], h4 = p->h[4];
	for (; n >= 16; n -= 16, m += 16) {
		h0 += r32(m) & 0x3ffffff; h1 += r32(m + 3) >> 2 & 0x3ffffff; h2 += r32(m + 6) >> 4 & 0x3ffffff;
		h3 += r32(m + 9) >> 6;    h4 += r32(m + 12) >> 8 | 1 << 24;
		uint64_t d0 = (uint64_t)h0 * r0 + (uint64_t)h1 * s4 + (uint64_t)h2 * s3 + (uint64_t)h3 * s2 + (uint64_t)h4 * s1;
		uint64_t d1 = (uint64_t)h0 * r1 + (uint64_t)h1 * r0 + (uint64_t)h2 * s4 + (uint64_t)h3 * s3 + (uint64_t)h4 * s2;
		uint64_t d2 = (uint64_t)h0 * r2 + (uint64_t)h1 * r1 + (uint64_t)h2 * r0 + (uint64_t)h3 * s4 + (uint64_t)h4 * s3;
		uint64_t d3 = (uint64_t)h0 * r3 + (uint64_t)h1 * r2 + (uint64_t)h2 * r1 + (uint64_t)h3 * r0 + (uint64_t)h4 * s4;
		uint64_t d4 = (uint64_t)h0 * r4 + (uint64_t)h1 * r3 + (uint64_t)h2 * r2 + (uint64_t)h3 * r1 + (uint64_t)h4 * r0;
		uint32_t c = (uint32_t)(d0 >> 26); h0 = (uint32_t)d0 & 0x3ffffff;
		d1 += c; c = (uint32_t)(d1 >> 26); h1 = (uint32_t)d1 & 0x3ffffff;
		d2 += c; c = (uint32_t)(d2 >> 26); h2 = (uint32_t)d2 & 0x3ffffff;
		d3 += c; c = (uint32_t)(d3 >> 26); h3 = (uint32_t)d3 & 0x3ffffff;
		d4 += c; c = (uint32_t)(d4 >> 26); h4 = (uint32_t)d4 & 0x3ffffff;
		h0 += c * 5; c = h0 >> 26; h0 &= 0x3ffffff; h1 += c;
	}
	p->h[0] = h0; p->h[1] = h1; p->h[2] = h2; p->h[3] = h3; p->h[4] = h4;
}

static void poly_end(Poly *p, uint8_t tag[16])
{
	uint32_t *h = p->h, g[5], c;
	c = h[1] >> 26; h[1] &= 0x3ffffff; h[2] += c; c = h[2] >> 26; h[2] &= 0x3ffffff; h[3] += c;
	c = h[3] >> 26; h[3] &= 0x3ffffff; h[4] += c; c = h[4] >> 26; h[4] &= 0x3ffffff; h[0] += c * 5;
	c = h[0] >> 26; h[0] &= 0x3ffffff; h[1] += c;
	c = 5;                                                 // g = h + 5 - 2^130
	for (int i = 0; i < 4; i++) { g[i] = h[i] + c; c = g[i] >> 26; g[i] &= 0x3ffffff; }
	g[4] = h[4] + c - (1u << 26);
	const uint32_t use = (g[4] >> 31) - 1;                 // all ones if h was too large
	for (int i = 0; i < 5; i++) h[i] = (h[i] & ~use) | (g[i] & use);
	const uint32_t w[4] = { h[0] | h[1] << 26, h[1] >> 6 | h[2] << 20, h[2] >> 12 | h[3] << 14, h[3] >> 18 | h[4] << 8 };
	uint64_t f = 0;
	for (int i = 0; i < 4; i++) { f = (uint64_t)w[i] + p->pad[i] + (f >> 32); w32(tag + i * 4, (uint32_t)f); }
}

static void authenticate(uint32_t s[16], const uint8_t *data, size_t n, uint8_t tag[16])
{
	uint32_t k[16];
	uint8_t kb[64], last[32] = { 0 };
	Poly p;
	s[12] = 0;
	chacha(s, k);
	memcpy(kb, k, 64);
	poly_start(&p, kb);
	const size_t whole = n & ~(size_t)15, rest = n - whole;
	poly_blocks(&p, data, whole);
	if (rest) memcpy(last, data + whole, rest);
	uint8_t *len = last + (rest ? 16 : 0);
	w32(len + 8, (uint32_t)n);                             // the lengths: nothing extra, n bytes
	poly_blocks(&p, last, rest ? 32 : 16);
	poly_end(&p, tag);
}

void seal(const uint8_t key[SEAL_KEY], uint32_t kind, uint32_t number, uint8_t *data, size_t n)
{
	uint32_t s[16];
	setup(s, key, kind, number);
	s[12] = 1;
	crypt(s, data, n);
	authenticate(s, data, n, data + n);
}

bool unseal(const uint8_t key[SEAL_KEY], uint32_t kind, uint32_t number, uint8_t *data, size_t n)
{
	uint32_t s[16];
	uint8_t tag[SEAL_TAG], diff = 0;
	setup(s, key, kind, number);
	authenticate(s, data, n, tag);
	for (int i = 0; i < SEAL_TAG; i++) diff |= tag[i] ^ data[n + i];
	if (diff) return false;
	s[12] = 1;
	crypt(s, data, n);
	return true;
}
