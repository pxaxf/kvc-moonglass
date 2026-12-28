// Encodes one strip of a 3DS screen. Integer only; several strips can be coded at once.
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
typedef struct { uint32_t recip[2][64]; int32_t zero[2][64]; uint32_t add[2][8], mask[2][8]; int quality; } Quant;
typedef struct { uint8_t y[16 * 240], cb[8 * 120], cr[8 * 120]; } StripWork __attribute__((aligned(8)));

void strip_init(void);
void quant_set(Quant *q, int quality);
// px: first column of the strip. fmt: 0 RGBA8, 1 BGR8, 2 RGB565, 3 RGB5A1, 4 RGBA4.
// step: 2 in the 800 column mode, else 1. cols: columns that exist (16, 32, or fewer at the end).
// Returns the length, 0 if it did not fit.
size_t strip_encode(StripWork *w, const uint8_t *px, int fmt, int stride, int step, int cols, bool half,
                    const Quant *q, uint8_t *dst, size_t cap);
// Two different strips practically never get the same number.
uint64_t strip_hash(const uint8_t *px, int stride, int columns);
#ifdef __cplusplus
}
#endif
