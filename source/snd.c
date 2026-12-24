#include "snd.h"
#include <string.h>

static s16 *ring[2];
static int  chan[2] = { -1, -1 }, nch;
static u32  timer;
static u64  wrote, t0;
static bool ready, running;

bool snd_init(void)
{
	if (ready) return true;
	if (R_FAILED(csndInit())) return false;
	ready = true;
	for (int c = 31, i = 0; c >= 0 && i < 2; c--) if (csndChannels & BIT(c)) chan[i++] = c;
	for (int i = 0; i < 2; i++) ring[i] = linearAlloc(SND_RING * 2);
	if (chan[1] < 0 || !ring[0] || !ring[1]) { snd_exit(); return false; }
	return true;
}

void snd_exit(void)
{
	if (!ready) return;
	snd_stop();
	csndExit();
	for (int i = 0; i < 2; i++) { if (ring[i]) linearFree(ring[i]); ring[i] = NULL; chan[i] = -1; }
	ready = false;
}

void snd_stop(void)
{
	if (!running) return;
	for (int i = 0; i < nch; i++) CSND_SetPlayState(chan[i], 0);
	csndExecCmds(true);
	running = false;
}

bool snd_prepare(int rate, int channels)
{
	if (!ready) return false;
	snd_stop();
	timer = CSND_TIMER(rate);
	if (timer < 0x42) timer = 0x42;
	if (timer > 0xFFFF) timer = 0xFFFF;
	nch = channels;
	wrote = 0;
	return true;
}

// The chip takes a sample every `timer` ticks of a quarter of the system clock.
u64  snd_played(void) { return running ? (svcGetSystemTick() - t0) / (4 * timer) : 0; }
bool snd_ran_dry(void) { return running && snd_played() >= wrote; }
int  snd_room(void) { s64 n = (s64)SND_RING - 256 - (s64)(wrote - snd_played()); return n < 0 ? 0 : n > SND_RING ? SND_RING : (int)n; }

void snd_write(const s16 *in, int n)
{
	while (n > 0) {
		u32 at = (u32)(wrote % SND_RING), k = SND_RING - at;
		if (k > (u32)n) k = n;
		for (int c = 0; c < nch; c++) {
			s16 *o = ring[c] + at;
			if (!in) memset(o, 0, k * 2);
			else if (nch == 1) memcpy(o, in, k * 2);
			else for (u32 i = 0; i < k; i++) o[i] = in[i * 2 + c];
			CSND_FlushDataCache(o, k * 2);
		}
		if (in) in += k * nch;
		wrote += k; n -= k;
	}
}

void snd_start(void)
{
	if (!ready || running) return;
	for (int c = 0; c < nch; c++) {
		u32 pa = osConvertVirtToPhys(ring[c]);
		u32 vol = nch == 1 ? 0x80008000u : c ? 0x80000000u : 0x8000u;
		CSND_SetChnRegs(SOUND_ENABLE | SOUND_REPEAT | SOUND_FORMAT_16BIT | SOUND_LINEAR_INTERP | SOUND_CHANNEL(chan[c]) | timer << 16,
		                pa, pa, SND_RING * 2, vol, 0);
	}
	csndExecCmds(true);                    // both sides start together
	t0 = svcGetSystemTick();
	running = true;
}
