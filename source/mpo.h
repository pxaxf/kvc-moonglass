// 3D photos: two JPEG files in one (.MPO), the left eye first, tied together by a
// "Multi-Picture Format" block (CIPA DC-007) in each.
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define MPF_SIZE 172                       // enough for either block, always this long

// size1, size2: of the whole JPEGs, blocks included. at: where the block will lie in the first one.
void mpf_build(uint8_t out[MPF_SIZE], bool second, uint32_t size1, uint32_t size2, uint32_t at);

// Finds the right eye's JPEG in a file. False if the picture is not 3D.
bool mpf_second(const uint8_t *file, size_t n, uint32_t *at, uint32_t *size);
