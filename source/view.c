#include "view.h"
#include "jpeg.h"
#include <string.h>

static inline int clamp(int v, int hi) { return v < 0 ? 0 : v > hi ? hi : v; }

void view_rows(const uint8_t *px, int w, int h, const View *v, int row, int n, int width, uint8_t *out)
{
	const int stride = w * 2, line = width * 2;
	if (!v->turned && v->mirrored) {
		for (int r = 0; r < n; r++, out += line) {
			const uint8_t *s = px + clamp(v->y + row + r, h - 1) * stride;
			for (int i = 0; i < width; i += 2) {                     // pairs, from the right
				const uint8_t *q = s + clamp(w - 2 - v->x - i, w - 2) * 2;
				uint8_t *d = out + i * 2;
				d[0] = q[2]; d[1] = q[1]; d[2] = q[0]; d[3] = q[3];
			}
		}
		return;
	}
	if (!v->turned) {
		for (int r = 0; r < n; r++, out += line) {
			const uint8_t *s = px + clamp(v->y + row + r, h - 1) * stride;
			const int fit = w - v->x < width ? w - v->x : width;
			memcpy(out, s + v->x * 2, fit * 2);
			for (int i = fit * 2; i < line; i += 4) memcpy(out + i, s + stride - 4, 4);
		}
		return;
	}
	// A row of the result is a column of the camera picture. Going along that
	// column in the outer loop reads the picture row by row, which the cache likes.
	// Two rows share one pair of colour values; the encoder averages over two
	// rows, so each gets the one that belongs to its own line.
	int step = v->turned == 1 ? -1 : 1, first = v->turned == 1 ? v->x + v->cw - 1 - row : v->x + row;
	if (v->mirrored) { first = w - 1 - first; step = -step; }
	for (int i = 0; i < width; i++) {
		const int y = v->turned == 1 ? v->y + i : v->y + v->ch - 1 - i;
		const uint8_t *s = px + clamp(y, h - 1) * stride;
		uint8_t *d = out + i * 2;
		int x = first;
		for (int r = 0; r < n; r++, x += step, d += line) {
			const int cx = clamp(x, w - 1);
			d[0] = s[cx * 2];
			if (i & 1) continue;
			// the pixel pair's U and V: from this line for even rows, from the next for odd ones
			const uint8_t *c = (r & 1) ? px + clamp(y + (v->turned == 1 ? 1 : -1), h - 1) * stride : s;
			c += (cx & ~1) * 2;
			d[1] = c[1];
			d[3] = c[3];
		}
	}
}

size_t view_encode(const uint8_t *px, int w, int h, const View *v, uint8_t *dst, size_t cap)
{
	static uint8_t strip[640 * 2 * 16];
	const int ow = view_w(v), oh = view_h(v), width = (ow + 15) & ~15;
	if (width > 640) return 0;
	if (!v->turned && !v->mirrored && !v->x && v->cw == w && !(w & 15) && !((v->y + v->ch) & 15) && v->y + v->ch <= h) {     // no copy needed
		jpeg_begin(ow, oh, dst, cap);
		for (int y = 0; y < oh; y += 16) jpeg_strip(px + (v->y + y) * w * 2);
		return jpeg_end();
	}
	jpeg_begin(ow, oh, dst, cap);
	for (int y = 0; y < oh; y += 16) {
		view_rows(px, w, h, v, y, 16, width, strip);
		jpeg_strip(strip);
	}
	return jpeg_end();
}
