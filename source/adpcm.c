#include "adpcm.h"
#include <string.h>

static const int16_t steps[89] = {
	7,8,9,10,11,12,13,14,16,17,19,21,23,25,28,31,34,37,41,45,50,55,60,66,73,80,88,97,107,118,130,143,
	157,173,190,209,230,253,279,307,337,371,408,449,494,544,598,658,724,796,876,963,1060,1166,1282,1411,
	1552,1707,1878,2066,2272,2499,2749,3024,3327,3660,4026,4428,4871,5358,5894,6484,7132,7845,8630,9493,
	10442,11487,12635,13899,15289,16818,18500,20350,22385,24623,27086,29794,32767 };
static const int8_t moves[8] = { -1, -1, -1, -1, 2, 4, 6, 8 };

void adpcm_block(Adpcm *a, const int16_t *in, uint8_t *out)
{
	int pred = in[0], idx = a->index;
	out[0] = (uint8_t)pred; out[1] = (uint8_t)(pred >> 8); out[2] = (uint8_t)idx; out[3] = 0;
	in++; out += 4;
	for (int i = 0; i < ADPCM_SAMPLES - 1; i++) {
		int step = steps[idx], d = in[i] - pred, code = 0, v = step >> 3;
		if (d < 0) { code = 8; d = -d; }
		if (d >= step)      { code |= 4; d -= step;      v += step; }
		if (d >= step >> 1) { code |= 2; d -= step >> 1; v += step >> 1; }
		if (d >= step >> 2) { code |= 1;                 v += step >> 2; }
		pred += code & 8 ? -v : v;
		if (pred > 32767) pred = 32767; else if (pred < -32768) pred = -32768;
		idx += moves[code & 7];
		if (idx < 0) idx = 0; else if (idx > 88) idx = 88;
		if (i & 1) out[i >> 1] |= (uint8_t)(code << 4); else out[i >> 1] = (uint8_t)code;
	}
	a->index = idx;
}

// Low-pass, 7 kHz at 32.7 kHz: what 16 kHz cannot hold would come back as noise.
static int32_t taps[15];

void resample_init(Resampler *r, int div)
{
	memset(r, 0, sizeof *r);
	r->div = div;
	if (!taps[7]) {
		// Hamming-windowed sinc, cutoff 7 / 32.728, scaled to 32768
		static const int32_t t[8] = { 13992, 9742, 1935, -1840, -1009, 273, 285, 2 };
		int32_t sum = t[0];
		for (int i = 1; i < 8; i++) sum += 2 * t[i];
		for (int i = 0; i < 8; i++) taps[7 + i] = taps[7 - i] = (int32_t)((int64_t)t[i] * 32768 / sum);
	}
}

int resample(Resampler *r, const int16_t *in, int n, int16_t *out)
{
	// input samples per output sample, 16.16: 32728.498 / div / 16000
	const uint32_t step = r->div == 1 ? 134056u : 67028u;
	int m = 0;
	for (int i = 0; i < n; i++) {
		int32_t y = in[i];
		if (r->div == 1) {
			r->hist[r->at] = in[i];
			int64_t acc = 1 << 14;
			for (int k = 0; k < 15; k++) acc += (int64_t)taps[k] * r->hist[(r->at - k) & 15];
			r->at = (r->at + 1) & 15;
			y = (int32_t)(acc >> 15);
			if (y > 32767) y = 32767; else if (y < -32768) y = -32768;
		}
		for (; r->phase < 0x10000; r->phase += step)
			out[m++] = (int16_t)(r->prev + (int32_t)(((int64_t)(y - r->prev) * r->phase) >> 16));
		r->phase -= 0x10000;
		r->prev = y;
	}
	return m;
}
