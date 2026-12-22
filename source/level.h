// Level metering and the AUTO gain assistant. No hardware access in here.
#pragma once
#include <stdint.h>

#define MIC_GAIN_MAX 119

typedef struct {
	int peak;        // peak of the last block, 0..32767, slowly falling
	int hold;        // peak hold marker
	int hold_ms;
	int clip_ms;     // > 0 while the clip light is on
} Level;

typedef struct {
	int active, left_ms, win_ms, win_peak;
} AutoGain;

void level_feed(Level *l, const int16_t *s, int n);
int  level_bar(int peak, int width);      // log scale, -54 dBFS .. 0 dBFS

void autogain_start(AutoGain *a);
// Feed every block; returns the gain that should be used from now on.
int  autogain_step(AutoGain *a, const int16_t *s, int n, int gain);
