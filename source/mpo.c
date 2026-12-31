#include "mpo.h"
#include <string.h>

static void w16(uint8_t *p, unsigned v) { p[0] = (uint8_t)(v >> 8); p[1] = (uint8_t)v; }
static void w32(uint8_t *p, uint32_t v) { w16(p, v >> 16); w16(p + 2, v & 0xFFFF); }

static uint8_t *field(uint8_t *p, int tag, int type, uint32_t count, uint32_t v)
{
	w16(p, tag); w16(p + 2, type); w32(p + 4, count); w32(p + 8, v);
	return p + 12;
}
enum { LONG = 4, RATIONAL = 5, UNDEF = 7, SRATIONAL = 10 };

void mpf_build(uint8_t out[MPF_SIZE], bool second, uint32_t size1, uint32_t size2, uint32_t at)
{
	enum { INDEX = 8, LIST = INDEX + 2 + 3 * 12 + 4, ATTR = LIST + 32, VALUES = ATTR + 2 + 5 * 12 + 4 };
	_Static_assert(8 + VALUES + 16 == MPF_SIZE, "size of the block");
	const uint32_t base = at + 8;          // offsets count from the "MM"
	memset(out, 0, MPF_SIZE);
	w16(out, 0xFFE2); w16(out + 2, MPF_SIZE - 2);
	memcpy(out + 4, "MPF", 4);
	uint8_t *t = out + 8, *p;
	memcpy(t, "MM\0\x2A", 4);
	w32(t + 4, second ? ATTR : INDEX);
	if (!second) {
		w16(t + INDEX, 3);
		p = field(t + INDEX + 2, 0xB000, UNDEF, 4, 0x30313030);       // "0100"
		p = field(p, 0xB001, LONG, 1, 2);
		p = field(p, 0xB002, UNDEF, 32, LIST);
		w32(p, ATTR);
		w32(t + LIST, 0x20020002); w32(t + LIST + 4, size1);          // shown where 3D is not possible
		w32(t + LIST + 16, 0x00020002); w32(t + LIST + 20, size2); w32(t + LIST + 24, size1 - base);
	}
	w16(t + ATTR, 5);
	p = field(t + ATTR + 2, 0xB000, UNDEF, 4, 0x30313030);
	p = field(p, 0xB101, LONG, 1, second ? 2 : 1);
	p = field(p, 0xB204, LONG, 1, 1);
	p = field(p, 0xB205, SRATIONAL, 1, VALUES);
	field(p, 0xB206, RATIONAL, 1, VALUES + 8);
	w32(t + VALUES + 4, 1);                                               // angle 0
	w32(t + VALUES + 8, 35); w32(t + VALUES + 12, 1000);                  // 35 mm between the lenses
}

static uint32_t r16(const uint8_t *p, bool le) { return le ? p[0] | p[1] << 8 : p[0] << 8 | p[1]; }
static uint32_t r32(const uint8_t *p, bool le) { return le ? r16(p, le) | r16(p + 2, le) << 16 : r16(p, le) << 16 | r16(p + 2, le); }

bool mpf_second(const uint8_t *f, size_t n, uint32_t *at, uint32_t *size)
{
	if (n < 4 || f[0] != 0xFF || f[1] != 0xD8) return false;
	for (size_t i = 2; i + 4 <= n && f[i] == 0xFF && f[i + 1] != 0xDA; ) {
		size_t len = r16(f + i + 2, false), t = i + 8, end = i + 2 + len;
		if (len < 2 || end > n) return false;
		if (f[i + 1] != 0xE2 || len < 30 || memcmp(f + i + 4, "MPF", 4)) { i = end; continue; }
		const bool le = f[t] == 'I';
		const size_t room = end - t;
		uint32_t d = r32(f + t + 4, le);
		if (d > room - 2) return false;
		uint32_t cnt = r16(f + t + d, le);
		for (uint32_t k = 0; k < cnt && d + 2 + k * 12 + 12 <= room; k++) {
			const uint8_t *e = f + t + d + 2 + k * 12;
			if (r16(e, le) != 0xB002) continue;
			uint32_t bytes = r32(e + 4, le), list = r32(e + 8, le);
			if (bytes < 32 || list > room || room - list < 32) return false;
			uint32_t sz = r32(f + t + list + 20, le), o = r32(f + t + list + 24, le);
			if (o > n - t || sz > n - t - o || sz < 4) return false;
			if (f[t + o] != 0xFF || f[t + o + 1] != 0xD8) return false;
			*at = (uint32_t)(t + o); *size = sz;
			return true;
		}
		return false;
	}
	return false;
}
