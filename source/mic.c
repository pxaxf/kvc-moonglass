#include "mic.h"
#include <malloc.h>
#include <string.h>

#define SHARED_SIZE 0x30000               // about three seconds
static u8  *shared;
static u32  data_size, pos;
static u8   old_gain;
static bool ready, running, have_gain;
static u64  last_data;

bool mic_setup(void)
{
	shared = memalign(0x1000, SHARED_SIZE);
	if (!shared) return false;
	memset(shared, 0, SHARED_SIZE);
	if (R_FAILED(micInit(shared, SHARED_SIZE))) { free(shared); shared = NULL; return false; }
	data_size = micGetSampleDataSize();
	have_gain = R_SUCCEEDED(MICU_GetGain(&old_gain));
	MICU_SetAllowShellClosed(true);
	return ready = true;
}

bool mic_start(void)
{
	if (!ready) return false;
	if (running) return true;
	*(vu32 *)(shared + data_size) = 0;
	pos = 0;
	MICU_SetPower(true);
	running = R_SUCCEEDED(MICU_StartSampling(MICU_ENCODING_PCM16_SIGNED, MICU_SAMPLE_RATE_32730,
	                                         0, data_size, true));
	last_data = svcGetSystemTick();
	return running;
}

void mic_stop(void)
{
	if (running) MICU_StopSampling();
	running = false;
}

void mic_teardown(void)
{
	if (!ready) return;
	mic_stop();
	if (have_gain) MICU_SetGain(old_gain);
	micExit();
	free(shared);
	shared = NULL;
	ready = false;
}

void mic_set_gain(int gain) { if (ready) MICU_SetGain((u8)gain); }

static u32 write_pos(void)
{
	u32 w = *(vu32 *)(shared + data_size) & ~1u;
	return w < data_size ? w : 0;
}

int mic_read(s16 *dst, int max)
{
	if (!running) return 0;
	u32 w = write_pos();
	u64 now = svcGetSystemTick();
	if (w == pos) {
		// some events, such as a sleep, silently end sampling: start again
		if (now - last_data > SYSCLOCK_ARM11 / 2) { mic_stop(); mic_start(); }
		return 0;
	}
	last_data = now;
	int n = 0;
	while (n < max && pos != w) {
		u32 end = w > pos ? w : data_size;
		u32 take = (end - pos) / 2;
		if (take > (u32)(max - n)) take = max - n;
		memcpy(dst + n, shared + pos, take * 2);
		n += take;
		pos += take * 2;
		if (pos >= data_size) pos = 0;
	}
	return n;
}

void mic_discard(void) { if (running) pos = write_pos(); }
