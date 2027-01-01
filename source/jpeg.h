// Baseline JPEG encoder for packed YUYV camera frames. Integer only.
// One picture at a time: the state is static.
#pragma once
#include <stddef.h>
#include <stdint.h>
#include "stamp.h"

#ifdef __cplusplus
extern "C" {
#endif

// quality: 1..100. Must be called before jpeg_encode_yuyv().
void jpeg_init(int quality);

// Date for the pictures that follow, written the way 3DS videos carry it. NULL = none.
void jpeg_set_stamp(const Stamp *s);

// The standard Huffman tables: 0 DC luma, 1 DC chroma, 2 AC luma, 3 AC chroma.
void jpeg_std_table(int id, const uint8_t **bits, const uint8_t **vals);

// The same, sixteen rows at a time, for pictures that are never whole in memory.
// Call begin, then strip for every 16 rows, then end (0 = did not fit in cap).
void   jpeg_begin(int width, int height, uint8_t *dst, size_t cap);
void   jpeg_strip(const uint8_t *yuyv);           // 16 rows of width * 2 bytes, width rounded up to 16
size_t jpeg_end(void);

// width must be a multiple of 16 and height a multiple of 16.
// Returns the number of bytes written, or 0 if the image did not fit in cap.
size_t jpeg_encode_yuyv(const uint8_t *src, int width, int height,
                        uint8_t *dst, size_t cap);

#ifdef __cplusplus
}
#endif
