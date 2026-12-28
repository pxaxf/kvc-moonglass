#pragma once
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
// Decodes one strip into planes that lie on their side as on the 3DS:
// y: 16 lines of `pitch`, cb/cr: 8 lines of `pitch / 2`. Returns 0 if the data is damaged.
int strip_decode(const uint8_t *src, size_t n, int mcus, int quality, uint8_t *y, uint8_t *cb, uint8_t *cr, int pitch);
#ifdef __cplusplus
}
#endif
