// The sound of 3DS Camera videos: 16 kHz mono IMA ADPCM in WAV blocks.
#pragma once
#include <stdint.h>

#define ADPCM_RATE    16000
#define ADPCM_BLOCK   1024                            // bytes
#define ADPCM_SAMPLES ((ADPCM_BLOCK - 4) * 2 + 1)     // 2041

typedef struct { int index; } Adpcm;
void adpcm_block(Adpcm *a, const int16_t *in, uint8_t *out);

// 32728.498 / div Hz -> 16 kHz.
typedef struct { int16_t hist[16]; int at, div; int32_t prev; uint32_t phase; } Resampler;
void resample_init(Resampler *r, int div);
int  resample(Resampler *r, const int16_t *in, int n, int16_t *out);   // out: n / 2 + 2 (div 1), n + 2 (div 2)
