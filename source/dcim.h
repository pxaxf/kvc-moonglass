// Finds the next file name of the Nintendo 3DS Camera: DCIM/1xxNIN03/HNI_nnnn.
#pragma once
#include <stdbool.h>
#include <stddef.h>
// ext: "AVI", "JPG" or "MPO". Makes the folder if needed.
bool dcim_next(char *out, size_t cap, const char *ext);
