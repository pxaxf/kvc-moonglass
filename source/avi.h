// AVI 1.0 container: one MJPEG video stream plus one mono sound stream (16-bit PCM or IMA ADPCM).
#pragma once
#include <stdint.h>
#include "stamp.h"

#define AVI_HEADER_SIZE 2048          // the first chunk starts here
#define AVI_AUDIO_RATE  32728         // the 3DS mic really runs at 32728.498 Hz

#define AVI_CK_VIDEO 0x63643030u      // "00dc"
#define AVI_CK_AUDIO 0x62773130u      // "01wb"

typedef struct {
	int      width, height, fps;
	int      rate;                    // audio samples per second, 0 = AVI_AUDIO_RATE
	int      block;                   // 0 = PCM, else bytes per IMA ADPCM block
	int      block_samples;           // samples in such a block
	uint32_t frames;                  // video chunks written
	uint32_t samples;                 // audio samples written
	uint32_t movi_bytes;              // bytes of chunks after AVI_HEADER_SIZE
	uint32_t index_entries;           // 0 while the file is still open
	uint32_t max_video, max_audio;    // largest chunk of each kind
	Stamp    stamp;                   // when it was recorded
} AviInfo;

typedef struct { uint32_t id, flags, offset, size; } AviIndexEntry;

// Fills exactly AVI_HEADER_SIZE bytes. Written once at start and once at end.
void avi_build_header(uint8_t *out, const AviInfo *info);

// 8-byte chunk header (also used for idx1).
void avi_chunk_header(uint8_t *out, uint32_t id, uint32_t size);
#define AVI_CK_INDEX 0x31786469u      // "idx1"
