// Finds the next file name of the Nintendo 3DS Camera: DCIM/1xxNIN03/HNI_nnnn.
#pragma once
#include <stdbool.h>
#include <stddef.h>
bool dcim_next(char *out, size_t cap);     // makes the folder if needed
