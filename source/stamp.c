#include "stamp.h"
#include "avi.h"
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

Stamp stamp_from_time(int64_t t)
{
	time_t v = (time_t)t;
	struct tm *m = gmtime(&v);             // the 3DS counts in local time
	if (!m) return (Stamp){ 0 };
	return (Stamp){ m->tm_year + 1900, m->tm_mon + 1, m->tm_mday, m->tm_hour, m->tm_min, m->tm_sec };
}
Stamp stamp_now(void) { return stamp_from_time(time(NULL)); }

bool stamp_ok(const Stamp *s)
{
	return s->year >= 2005 && s->year <= 2099 && s->month >= 1 && s->month <= 12 && s->day >= 1 && s->day <= 31 &&
	       s->hour >= 0 && s->hour < 24 && s->min >= 0 && s->min < 60 && s->sec >= 0 && s->sec <= 60;
}

uint64_t stamp_key(const Stamp *s)
{
	return ((((s->year * 100ull + s->month) * 100 + s->day) * 100 + s->hour) * 100 + s->min) * 100 + s->sec;
}

// -------------------------------------------------------------------- Exif
typedef struct { uint8_t *t; int at, data; } Ifd;     // t: start of the TIFF part
static void w16(uint8_t *p, unsigned v) { p[0] = v >> 8; p[1] = v; }
static void w32(uint8_t *p, uint32_t v) { w16(p, v >> 16); w16(p + 2, v & 0xFFFF); }

static void entry(Ifd *d, int tag, int type, uint32_t count, const void *v, int bytes)
{
	uint8_t *e = d->t + d->at;
	w16(e, tag); w16(e + 2, type); w32(e + 4, count);
	if (bytes <= 4) memcpy(e + 8, v, bytes);
	else { w32(e + 8, d->data); memcpy(d->t + d->data, v, bytes); d->data += (bytes + 1) & ~1; }
	d->at += 12;
}
static void str(Ifd *d, int tag, const char *s) { entry(d, tag, 2, strlen(s) + 1, s, strlen(s) + 1); }
static void sht(Ifd *d, int tag, int v)      { uint8_t b[2]; w16(b, v); entry(d, tag, 3, 1, b, 2); }
static void lng(Ifd *d, int tag, uint32_t v) { uint8_t b[4]; w32(b, v); entry(d, tag, 4, 1, b, 4); }
static void rat(Ifd *d, int tag, uint32_t v) { uint8_t b[8]; w32(b, v); w32(b + 4, 1); entry(d, tag, 5, 1, b, 8); }

// The same fields, in the same order, as in the 3DS's own files (3dbrew.org/wiki/MPO).
void exif_build(uint8_t out[EXIF_SIZE], const Stamp *s, int width, int height)
{
	enum { N0 = 9, N1 = 9, N2 = 3, I0 = 8, I1 = I0 + 6 + 12 * N0, I2 = I1 + 6 + 12 * N1, DATA = I2 + 6 + 12 * N2 };
	char date[24];
	memset(out, 0, EXIF_SIZE);
	w16(out, 0xFFE1); w16(out + 2, EXIF_SIZE - 2);
	memcpy(out + 4, "Exif\0\0", 6);
	Ifd d = { out + 10, I0 + 2, DATA };
	memcpy(d.t, "MM\0\x2A\0\0\0\x08", 8);
	snprintf(date, sizeof date, "%04u:%02u:%02u %02u:%02u:%02u", s->year % 10000u, s->month % 100u, s->day % 100u,
	         s->hour % 100u, s->min % 100u, s->sec % 100u);

	w16(d.t + I0, N0);
	str(&d, 0x010F, "Nintendo");
	str(&d, 0x0110, "Nintendo 3DS");
	rat(&d, 0x011A, 72);
	rat(&d, 0x011B, 72);
	sht(&d, 0x0128, 2);
	str(&d, 0x0131, "Moonglass");
	str(&d, 0x0132, date);
	sht(&d, 0x0213, 2);
	lng(&d, 0x8769, I1);

	d.at = I1 + 2; w16(d.t + I1, N1);
	entry(&d, 0x9000, 7, 4, "0220", 4);
	str(&d, 0x9003, date);
	str(&d, 0x9004, date);
	entry(&d, 0x9101, 7, 4, "\1\2\3\0", 4);
	entry(&d, 0xA000, 7, 4, "0100", 4);
	sht(&d, 0xA001, 1);
	lng(&d, 0xA002, width);
	lng(&d, 0xA003, height);
	lng(&d, 0xA005, I2);

	d.at = I2 + 2; w16(d.t + I2, N2);
	entry(&d, 0x0001, 2, 4, "R98", 4);
	entry(&d, 0x0002, 7, 4, "0100", 4);
	str(&d, 0x1000, "JPEG Exif Ver 2.2");
}

size_t exif_build_photo(uint8_t *out, size_t cap, const Stamp *s, int width, int height, const uint8_t *thumb, size_t n)
{
	enum { NEXT = 8 + 2 + 12 * 9, I = EXIF_SIZE - 10, N = 6, DATA = I + 6 + 12 * N, PIC = DATA + 16 };
	const size_t all = 10 + PIC + ((n + 1) & ~(size_t)1);
	if (all > cap || all - 2 > 0xFFFF) return 0;
	exif_build(out, s, width, height);
	memset(out + EXIF_SIZE, 0, all - EXIF_SIZE);
	w16(out + 2, (unsigned)(all - 2));
	Ifd d = { out + 10, I + 2, DATA };
	w32(d.t + NEXT, I);                    // the second directory describes the small picture
	w16(d.t + I, N);
	sht(&d, 0x0103, 6);
	rat(&d, 0x011A, 72);
	rat(&d, 0x011B, 72);
	sht(&d, 0x0128, 2);
	lng(&d, 0x0201, PIC);
	lng(&d, 0x0202, (uint32_t)n);
	memcpy(d.t + PIC, thumb, n);
	return all;
}

static int digits(const uint8_t *p, int n)
{
	int v = 0;
	for (; n--; p++) { if (*p < '0' || *p > '9') return -1; v = v * 10 + *p - '0'; }
	return v;
}

// Any "yyyy:mm:dd hh:mm:ss" in the first Exif block will do.
bool exif_find(const uint8_t *b, size_t n, Stamp *out)
{
	for (size_t i = 0; i + 6 < n; i++) {
		if (memcmp(b + i, "Exif\0\0", 6)) continue;
		size_t end = i + 1200 < n ? i + 1200 : n;
		for (size_t k = i + 6; k + 19 <= end; k++) {
			const uint8_t *p = b + k;
			if (p[4] != ':' || p[7] != ':' || p[10] != ' ' || p[13] != ':' || p[16] != ':') continue;
			Stamp s = { digits(p, 4), digits(p + 5, 2), digits(p + 8, 2), digits(p + 11, 2), digits(p + 14, 2), digits(p + 17, 2) };
			if (stamp_ok(&s)) { *out = s; return true; }
		}
		return false;
	}
	return false;
}

// -------------------------------------------------------- older Moonglass clips
static uint32_t r32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }
static void     l32(uint8_t *p, uint32_t v) { p[0] = v; p[1] = v >> 8; p[2] = v >> 16; p[3] = v >> 24; }

static bool all(int fd, uint32_t at, void *p, uint32_t n, bool wr)
{
	if (lseek(fd, (off_t)at, SEEK_SET) != (off_t)at) return false;
	for (uint8_t *b = p; n; ) {
		ssize_t k = wr ? write(fd, b, n) : read(fd, b, n);
		if (k <= 0) return false;
		b += k; n -= (uint32_t)k;
	}
	return true;
}

// These clips have spare room (JUNK) right before their first picture. The
// picture grows into it by one Exif block; nothing after it has to move.
bool avi_add_date(const char *path, const Stamp *s)
{
	static const uint8_t jfif[22] = { 0xFF,0xD8,0xFF,0xE0,0,16,'J','F','I','F',0,1,1,0,0,1,0,1,0,0,0xFF,0xDB };
	enum { MOVI = AVI_HEADER_SIZE - 12, PIC = AVI_HEADER_SIZE + 8, HEAD = 4096, X = EXIF_SIZE };
	bool ok = false;
	uint8_t *h = malloc(HEAD), *idx = NULL;
	int fd = open(path, O_RDWR);
	if (!h || fd < 0 || !stamp_ok(s) || !all(fd, 0, h, HEAD, false)) goto out;
	if (memcmp(h, "RIFF", 4) || memcmp(h + 8, "AVI LIST", 8) || memcmp(h + 88, "LIST", 4) || memcmp(h + 100, "strh", 4)) goto out;
	uint32_t junk = 20 + r32(h + 16);
	if (junk > MOVI - 8 - X || memcmp(h + junk, "JUNK", 4) || junk + 8 + r32(h + junk + 4) != MOVI) goto out;
	if (memcmp(h + MOVI, "LIST", 4) || memcmp(h + MOVI + 8, "movi00dc", 8) || memcmp(h + PIC, jfif, sizeof jfif)) goto out;
	uint32_t movi = r32(h + MOVI + 4), pic = r32(h + MOVI + 16), at = MOVI + 8 + movi, max = pic + X;
	uint8_t ih[8];
	if (!all(fd, at, ih, 8, false) || memcmp(ih, "idx1", 4)) goto out;
	uint32_t n = r32(ih + 4);
	if (n < 16 || n % 16 || n > 64u << 20 || !(idx = malloc(n)) || !all(fd, at + 8, idx, n, false)) goto out;
	if (memcmp(idx, "00dc", 4) || r32(idx + 8) != 4 || r32(idx + 12) != pic) goto out;

	l32(idx + 12, pic + X);
	for (uint32_t i = 16; i < n; i += 16) l32(idx + i + 8, r32(idx + i + 8) + X);
	l32(h + junk + 4, MOVI - X - junk - 8);
	uint8_t *m = h + MOVI - X;
	memcpy(m, "LIST", 4); l32(m + 4, movi + X); memcpy(m + 8, "movi00dc", 8); l32(m + 16, pic + X);
	memset(m + 20, 0, 20);
	memcpy(m + 20, "\xFF\xD8\xFF\xE0\0\x10" "AVI1", 10);
	exif_build(m + 40, s, (int)r32(h + 64), (int)r32(h + 68));
	if (r32(h + 60) < max) l32(h + 60, max);       // largest chunk, for the file and the stream
	if (r32(h + 144) < max) l32(h + 144, max);
	ok = all(fd, at + 8, idx, n, true) && all(fd, 0, h, HEAD, true);
out:
	if (fd >= 0 && close(fd) != 0) ok = false;
	free(h); free(idx);
	return ok;
}
