// The part of a camera picture that is recorded, and how the console is held.
#pragma once
#include <stddef.h>
#include <stdint.h>

// turned: 0 = held normally, 1 = top screen on the left, 2 = top screen on the right
typedef struct {
	int x, y, cw, ch;        // cut out of the camera picture; x even, and for turned ones cw even
	int turned;              // the file's picture is ch x cw then, else cw x ch
	int mirrored;            // the camera delivers it like a mirror, as the 3DS's selfie camera does;
	                         // x and y mean the right way round, which is also how it is recorded
} View;

static inline int view_w(const View *v) { return v->turned ? v->ch : v->cw; }
static inline int view_h(const View *v) { return v->turned ? v->cw : v->ch; }

// Copies rows [row, row + n) of the finished picture as YUYV, `width` (even) pixels each.
// What lies beyond the cut is taken from the camera picture, or repeated at its edge.
void view_rows(const uint8_t *yuyv, int w, int h, const View *v, int row, int n, int width, uint8_t *out);

// One JPEG of the view. 0 = did not fit in cap.
size_t view_encode(const uint8_t *yuyv, int w, int h, const View *v, uint8_t *dst, size_t cap);
