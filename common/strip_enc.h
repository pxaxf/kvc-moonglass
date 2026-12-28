// Encodes one strip of a 3DS screen. Integer only; several strips can be coded at once.
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
typedef struct { uint32_t recip[2][64]; int32_t zero[2][64]; uint32_t add[2][8], mask[2][8]; int flat[2], quality; } Quant;
typedef struct { uint8_t y[256], cb[64], cr[64]; } BlockWork __attribute__((aligned(8)));

void strip_init(void);
void quant_set(Quant *q, int quality);
// px: first column of the strip. fmt: 0 RGBA8, 1 BGR8, 2 RGB565, 3 RGB5A1, 4 RGBA4.
// step: 2 in the 800 column mode, else 1. cols: columns that exist (16, 32, or fewer at the end).
// Blocks in `fine` are coded with qf, those in `main` with q, the others are left out.
// Returns the length, 0 if it did not fit.
size_t strip_encode(BlockWork *w, const uint8_t *px, int fmt, int stride, int step, int cols, bool half,
                    uint32_t main, uint32_t fine, const Quant *q, const Quant *qf, uint8_t *dst, size_t cap);
// One number per block of the strip; a changed block practically never keeps its number.
void strip_hash(const uint8_t *px, int bpp, int stride, int step, int cols, bool half, uint32_t *out);
#ifdef __cplusplus
}
#endif
