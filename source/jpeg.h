// Baseline JPEG encoder for packed YUYV 4:2:2 camera frames. Integer only.
// One picture at a time: the state is static.
#pragma once
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// quality: 1..100. Must be called before jpeg_encode_yuyv().
void jpeg_init(int quality);

// The same, eight rows at a time, for pictures that are never whole in memory.
// Call begin, then strip for every 8 rows, then end (0 = did not fit in cap).
void   jpeg_begin(int width, int height, uint8_t *dst, size_t cap);
void   jpeg_strip(const uint8_t *yuyv);           // 8 rows of width * 2 bytes
size_t jpeg_end(void);

// width must be a multiple of 16 and height a multiple of 8.
// Returns the number of bytes written, or 0 if the image did not fit in cap.
size_t jpeg_encode_yuyv(const uint8_t *src, int width, int height,
                        uint8_t *dst, size_t cap);

#ifdef __cplusplus
}
#endif
