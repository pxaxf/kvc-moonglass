// Game sound. How a finished block is recognised follows 3DS Recorder's audio.c
// (MIT, (C) 2026 BolgarMaxym97): the DSP fills two places in turn, about every 4.9 ms;
// a block that changed is taken once it reads the same twice in a row.
#include "sound.h"
#include "hw.h"
#include "proto.h"
#include <string.h>

#define N     160
#define RING  64                        // 0.3 s
#define PACK  3                         // blocks in one packet: 15 ms

typedef struct { u32 us; u32 pcm[N]; } Item;
static Item ring[RING];
static volatile u32 head, tail;
static volatile bool on;
static u32 last[2][N], cur[2][N], prev[2][N];
static bool active[2];
static u64  start[2];
static LightEvent wake;

static u32 us_of(u64 tick) { return (u32)(tick * 1000 / (SYSCLOCK_ARM11 / 1000)); }

static void poll(void)
{
	if (!hw_dsp_on()) return;
	u64 now = svcGetSystemTick();
	bool done[2] = { false, false };
	for (int r = 0; r < 2; r++) {
		hw_dsp_read(r, cur[r]);
		if (!memcmp(cur[r], last[r], sizeof cur[r])) { active[r] = false; continue; }
		if (!active[r]) { active[r] = true; start[r] = now; }
		else if (!memcmp(cur[r], prev[r], sizeof cur[r])) { done[r] = true; continue; }
		memcpy(prev[r], cur[r], sizeof cur[r]);
	}
	int first = done[0] && done[1] && start[1] < start[0];
	for (int k = 0; k < 2; k++) {
		int r = k ^ first;
		if (!done[r]) continue;
		active[r] = false;
		memcpy(last[r], cur[r], sizeof cur[r]);
		u32 h = head;
		if (h - __atomic_load_n(&tail, __ATOMIC_ACQUIRE) >= RING) continue;       // the network is behind
		ring[h % RING].us = us_of(start[r]);
		memcpy(ring[h % RING].pcm, cur[r], sizeof cur[r]);
		__atomic_store_n(&head, h + 1, __ATOMIC_RELEASE);
	}
}

static void thread(void *arg)
{
	(void)arg;
	for (;;) {
		if (!on) { LightEvent_Wait(&wake); continue; }
		poll();
		// Old 3DS: 1 ms only while a block waits for its second look, else games' music can stutter
		svcSleepThread(hw_new3ds || active[0] || active[1] ? 1000000 : 2000000);
	}
}

void sound_init(void)
{
	LightEvent_Init(&wake, RESET_ONESHOT);
	threadCreate(thread, NULL, 0x1000, 0x18, 1, true);
}

void sound_on(bool yes)
{
	if (yes == on) return;
	if (yes) { __atomic_store_n(&tail, head, __ATOMIC_RELEASE); on = true; LightEvent_Signal(&wake); }
	else on = false;
}

bool sound_ready(void)
{
	u32 n = __atomic_load_n(&head, __ATOMIC_ACQUIRE) - tail;
	return n >= PACK || (n && us_of(svcGetSystemTick()) - ring[tail % RING].us > 20000);
}

// ----------------------------------------------------------------- IMA ADPCM
static const s16 steps[89] = { 7,8,9,10,11,12,13,14,16,17,19,21,23,25,28,31,34,37,41,45,50,55,60,66,73,80,88,97,107,118,130,143,
	157,173,190,209,230,253,279,307,337,371,408,449,494,544,598,658,724,796,876,963,1060,1166,1282,1411,1552,1707,1878,2066,
	2272,2499,2749,3024,3327,3660,4026,4428,4871,5358,5894,6484,7132,7845,8630,9493,10442,11487,12635,13899,15289,16818,18500,
	20350,22385,24623,27086,29794,32767 };
static const s8 turn[8] = { -1, -1, -1, -1, 2, 4, 6, 8 };
static int pred[2], idx[2];

static inline u32 code(int c, int s)
{
	int st = steps[idx[c]], d = s - pred[c], v = st >> 3;
	u32 n = 0;
	if (d < 0) { n = 8; d = -d; }
	if (d >= st) { n |= 4; d -= st; v += st; }
	st >>= 1;
	if (d >= st) { n |= 2; d -= st; v += st; }
	st >>= 1;
	if (d >= st) { n |= 1; v += st; }
	int p = pred[c] + (n & 8 ? -v : v), i = idx[c] + turn[n & 7];
	pred[c] = p > 32767 ? 32767 : p < -32768 ? -32768 : p;
	idx[c] = i < 0 ? 0 : i > 88 ? 88 : i;
	return n;
}

u32 sound_pack(u8 *dst)
{
	u32 t = tail, n = __atomic_load_n(&head, __ATOMIC_ACQUIRE) - t;
	if (!n) return 0;
	static u16 no;
	McAudio a = { .us = ring[t % RING].us, .no = no++, .pred = { (s16)pred[0], (s16)pred[1] }, .index = { (u8)idx[0], (u8)idx[1] } };
	u8 *o = dst + sizeof a;
	u32 k = 0, before = a.us;
	for (; k < n && k < PACK; k++) {
		const Item *it = &ring[(t + k) % RING];
		if (k && it->us - before > 8500) break;          // something is missing in between: a new message
		before = it->us;
		for (int i = 0; i < N; i++) { u32 s = it->pcm[i]; *o++ = (u8)(code(0, (s16)s) | code(1, (s16)(s >> 16)) << 4); }
	}
	__atomic_store_n(&tail, t + k, __ATOMIC_RELEASE);
	a.samples = (u16)(k * N);
	memcpy(dst, &a, sizeof a);
	return (u32)(o - dst);
}
