// Baseline JPEG decoder that draws straight into a 3DS framebuffer.
// Can halve the picture up to three times while decoding, which also makes it faster.
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct { uint16_t *px; int w, h; } Canvas;      // RGB565, columns first, bottom row first

bool jpeg_size(const uint8_t *src, size_t n, int *w, int *h);

// The picture's top left corner goes to x, y (may be negative). False if the
// data is no baseline JPEG; damaged pictures are drawn as far as possible.
bool jpeg_draw(const uint8_t *src, size_t n, int halvings, Canvas c, int x, int y);
