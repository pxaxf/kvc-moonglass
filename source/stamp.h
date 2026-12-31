// Dates inside files. The 3DS Camera reads them from Exif data in the JPEG
// pictures, also for videos; without them it shows the year 1900.
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct { int year, month, day, hour, min, sec; } Stamp;

#define EXIF_SIZE 480                      // the whole APP1 segment, always the same

Stamp    stamp_now(void);
Stamp    stamp_from_time(int64_t unix_seconds);
bool     stamp_ok(const Stamp *s);         // a believable date?
uint64_t stamp_key(const Stamp *s);        // for sorting: yyyymmddhhmmss

void exif_build(uint8_t out[EXIF_SIZE], const Stamp *s, int width, int height);
// For photos: the same with a small JPEG for lists inside. Returns the size, 0 = no room.
size_t exif_build_photo(uint8_t *out, size_t cap, const Stamp *s, int width, int height, const uint8_t *thumb, size_t thumb_n);
bool exif_find(const uint8_t *data, size_t n, Stamp *out);

// Adds the date to a clip of Moonglass 2.3 or older, without copying it.
// False if it is not such a clip, has a date already, or could not be written.
bool avi_add_date(const char *path, const Stamp *s);
