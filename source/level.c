#include "level.h"
#include <stdlib.h>

#define MS(n) ((n) * 1000 / 32728)

static int block_peak(const int16_t *s, int n)
{
	int p = 0;
	for (int i = 0; i < n; i++) { int v = abs(s[i]); if (v > p) p = v; }
	return p;
}

void level_feed(Level *l, const int16_t *s, int n)
{
	int ms = MS(n), p = block_peak(s, n);
	int fall = l->peak - l->peak * ms / 300;
	l->peak = p > fall ? p : (fall > 0 ? fall : 0);
	if (p >= l->hold)            { l->hold = p; l->hold_ms = 1200; }
	else if ((l->hold_ms -= ms) <= 0) { l->hold = l->peak; l->hold_ms = 0; }
	if (p >= 32000) l->clip_ms = 1500;
	else if (l->clip_ms > 0) l->clip_ms -= ms;
}

int level_bar(int peak, int width)
{
	if (peak < 64) return 0;
	int oct = 31 - __builtin_clz(peak);                        // 6..14
	int frac = ((peak - (1 << oct)) << 8) >> oct;              // 0..255
	int v = ((oct - 6) * 256 + frac) * width / (9 * 256);
	return v > width ? width : v;
}

void autogain_start(AutoGain *a)
{
	a->active = 1; a->left_ms = 6000; a->win_ms = 0; a->win_peak = 0;
}

int autogain_step(AutoGain *a, const int16_t *s, int n, int gain)
{
	if (!a->active) return gain;
	int ms = MS(n), p = block_peak(s, n);
	if (p > a->win_peak) a->win_peak = p;
	a->win_ms += ms; a->left_ms -= ms;

	if (p > 23000) {                       // above -3 dBFS: back off right away
		gain -= 6; a->win_ms = 0; a->win_peak = 0;
	} else if (a->win_ms >= 400) {
		if      (a->win_peak > 13000) gain -= 2;   // target: peaks -14..-8 dBFS
		else if (a->win_peak < 1500)  gain += 8;
		else if (a->win_peak < 6500)  gain += 4;
		a->win_ms = 0; a->win_peak = 0;
	}
	if (gain < 0) gain = 0;
	if (gain > MIC_GAIN_MAX) gain = MIC_GAIN_MAX;
	if (a->left_ms <= 0) a->active = 0;
	return gain;
}
