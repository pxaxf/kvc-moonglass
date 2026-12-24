// The microphone for the outside module, behind the same interface as the app's
// mic.c. Reduced from 3DS Recorder's sysmod/source/parts/mic.c
// (github.com/BolgarMaxym97/3ds-recorder, MIT, (C) 2026 BolgarMaxym97).
//
// Not through mic:u. That service has one session for the whole console, and a
// program that asks for it while someone else holds it crashes. Instead:
//  - while no program samples, the chip's own FIFO is emptied here;
//  - while one does (HOME Menu always does), the buffer that the mic module
//    fills for it is read along, without touching the chip.
// An application that used the mic itself keeps it until it is closed.
#include "hw.h"
#include "jackmic.h"
#include "mem.h"
#include "mic.h"
#include <stdlib.h>
#include <string.h>

Result svcMapProcessMemoryEx(Handle dst, u32 dva, Handle src, u32 sva, u32 size, u32 flags);
Result svcUnmapProcessMemoryEx(Handle p, u32 va, u32 size);

#define MIC_CNT   (*(volatile u16 *)0x1EC62000u)   // 8 empty, 11 overrun, 12 clear, 15 enable
#define MIC_FIFO  (*(volatile u32 *)0x1EC62004u)   // two samples
#define CNT_SETUP 0xE00Fu
#define CNT_ON    0x8000u
#define CNT_MINE  (CNT_ON | 1u << 2 | 1u)          // 16364 Hz, no interrupts
#define HZ        16364u
#define TICKS     (8192u * 2u)
#define BUF       0x10000u                         // two seconds
#define LAG       656u                             // bytes behind the clock before silence goes in
#define MUTE      (HZ / 4)                         // the chip swings to full scale when switched on
#define FADE      (HZ / 10)

static u8    *buf;
static vu32   wpos;
static u32    rpos;
static u64    t0, free_at, shy_tid;
static u32    fresh;
static vu8    run, mine;
static Thread thread;
static int    want_gain = 40;
static MicChoice want_mic = MIC_JACK;
static bool   gain_set;
static u32    gain_was;

// ----------------------------------------------------------- codec commands
static Result codec(u32 header, u32 *val)
{
	Handle h = hw_steal("cdc:MIC");
	if (!h) return -1;
	u32 *c = getThreadCommandBuffer();
	c[0] = header; c[1] = *val;
	Result r = svcSendSyncRequest(h);
	if (R_SUCCEEDED(r)) r = (Result)c[1];
	*val = c[2];
	svcCloseHandle(h);
	return r;
}
#define CDC_SETGAIN  0x00010040u
#define CDC_GETGAIN  0x00020000u
#define CDC_SETPOWER 0x00030040u

static void power_and_gain(void)
{
	u32 v = 1;
	codec(CDC_SETPOWER, &v);
	if (!gain_set && R_SUCCEEDED(codec(CDC_GETGAIN, &gain_was)) && gain_was <= 119) {
		v = (u32)want_gain;
		gain_set = R_SUCCEEDED(codec(CDC_SETGAIN, &v));
	}
}

static void gain_back(void)
{
	u32 now = 0;
	if (!gain_set) return;
	gain_set = false;
	if (R_SUCCEEDED(codec(CDC_GETGAIN, &now)) && now == (u32)want_gain) codec(CDC_SETGAIN, &gain_was);
}

// ------------------------------------------------------------- sample output
static void put(u32 two) { *(u32 *)(buf + wpos % BUF) = two; __dmb(); wpos += 4; }

static void pad(u32 behind)
{
	u32 due = (u32)((svcGetSystemTick() - t0) / TICKS) * 2 & ~3u;
	if ((s32)(due - wpos) <= (s32)behind) return;
	while ((s32)(due - wpos) > 0) put(0);
}

static u32 fade(u32 w)
{
	if (fresh >= MUTE + FADE) return w;
	s32 k = fresh < MUTE ? 0 : (s32)(fresh - MUTE);
	fresh += 2;
	s32 a = (s16)w * k / (s32)FADE, b = (s16)(w >> 16) * k / (s32)FADE;
	return ((u32)a & 0xFFFF) | (u32)b << 16;
}

static void arm(void) { MIC_CNT = 0; MIC_CNT = 0x1000; MIC_CNT = CNT_MINE; }

// --------------------------------------- listening along with another program
#define SHARE_VA  0x0B100000u
#define SHARE_MAX 0x80000u
static struct {
	vu8 on, busy;
	Handle proc;
	u16 cnt;
	u32 size, hz, last, seen, width, is_unsigned, bytes, mid[2], num[2], phase, have, q16;
	s32 prev, cur;
	u64 from;
	int tries;
} sh;

static void share_out(s32 x)
{
	x = x > 32767 ? 32767 : x < -32768 ? -32768 : x;
	if (!sh.have) { sh.cur = x; sh.have = 1; return; }
	sh.have = 0;
	put(((u32)sh.cur & 0xFFFF) | (u32)x << 16);
}

static void share_in(s32 x)                       // resamples to HZ, linear
{
	x = (s32)(((s64)x * (s32)sh.q16) >> 16);
	u32 step = (u32)(((u64)sh.hz << 16) / HZ);
	for (; sh.phase < 0x10000; sh.phase += step)
		share_out(sh.prev + (s32)(((s64)(x - sh.prev) * (s32)sh.phase) >> 16));
	sh.phase -= 0x10000;
	sh.prev = x;
}

static void share_poll(void)
{
	const u32 area = sh.size - 4;
	const u8 *b = (const u8 *)SHARE_VA;
	u32 off = *(volatile const u32 *)(SHARE_VA + area);
	if (off >= area) { pad(0); return; }
	if (!sh.seen) { sh.seen = 1; sh.last = off; sh.from = svcGetSystemTick(); pad(0); return; }
	u32 n = (off + area - sh.last) % area;

	if (!sh.width) {      // measure the format: bytes per second, and where silence sits
		for (u32 i = 0; i < n; i++) {
			u32 at = (sh.last + i) % area, hi = at & 1, m = b[at] >= 0x40 && b[at] < 0xC0;
			sh.mid[0] += m; sh.num[0]++;
			sh.mid[1] += m & hi; sh.num[1] += hi;
		}
		sh.bytes += n; sh.last = off;
		pad(0);
		u64 ms = (svcGetSystemTick() - sh.from) / (SYSCLOCK_ARM11 / 1000);
		if (ms < 200 || sh.bytes < 1024) return;
		sh.width = (u32)((u64)sh.bytes * 1000 / ms) > sh.hz * 3 / 2 ? 2 : 1;
		sh.is_unsigned = sh.mid[sh.width - 1] * 2 > sh.num[sh.width - 1];
		sh.last -= sh.width == 2 ? sh.last & 1 : 0;
		sh.prev = 0; sh.phase = 0; sh.have = 0;
		return;
	}
	n -= n % sh.width;
	for (u32 i = 0; i < n; i += sh.width) {
		u32 at = (sh.last + i) % area;
		s32 v;
		if (sh.width == 1) v = sh.is_unsigned ? ((s32)b[at] - 128) * 256 : (s32)(s8)b[at] * 256;
		else { u16 w = (u16)(b[at] | b[(at + 1) % area] << 8); v = sh.is_unsigned ? (s32)w - 32768 : (s16)w; }
		share_in(v);
	}
	sh.last = (sh.last + n) % area;
	pad(LAG);
}

static Handle mic_module(void)
{
	u32 pids[64]; s32 n = 0;
	if (R_FAILED(svcGetProcessList(&n, pids, 64))) return 0;
	for (s32 i = 0; i < n; i++) {
		Handle h; s64 tid = 0;
		if (R_FAILED(svcOpenProcess(&h, pids[i]))) continue;
		if (R_SUCCEEDED(svcGetProcessInfo(&tid, h, 0x10001)) && ((u64)tid & ~0xF0000000ull) == 0x0004013000002002ull) return h;
		svcCloseHandle(h);
	}
	return 0;
}

static void share_open(u16 cnt)
{
	if (sh.on || sh.tries >= 40) return;
	sh.tries++;
	Handle p = mic_module();
	if (!p) return;
	u32 best = 0, size = 0, at = 0x10000000u;
	for (int i = 0; i < 200 && at < 0x14000000u; i++) {
		MemInfo m; PageInfo g;
		if (R_FAILED(svcQueryProcessMemory(&m, &g, p, at)) || m.base_addr + m.size <= at) break;
		if (m.state == MEMSTATE_SHARED && (m.perm & MEMPERM_READ) && m.base_addr >= 0x10000000u &&
		    m.size <= SHARE_MAX && m.size > size) { best = m.base_addr; size = m.size; }
		at = m.base_addr + m.size;
	}
	if (!best || R_FAILED(svcMapProcessMemoryEx(CUR_PROCESS_HANDLE, SHARE_VA, p, best, size, 0))) {
		mg_log("mic: a program samples, its buffer could not be read");
		svcCloseHandle(p);
		return;
	}
	int tries = sh.tries;
	memset((void *)&sh, 0, sizeof sh);
	sh.tries = tries; sh.proc = p; sh.cnt = cnt; sh.size = size;
	sh.hz = 32728u / ((cnt >> 2 & 3u) + 1u);
	u32 g = (u32)want_gain, q = 0x10000;          // its gain brought to ours, 0.5 dB per step
	codec(CDC_GETGAIN, &g);
	for (u32 i = g; i < (u32)want_gain && q < 0x80000; i++) q = (u32)(((u64)q * 69421u) >> 16);
	for (u32 i = (u32)want_gain; i < g && g <= 119; i++) q = (u32)(((u64)q << 16) / 69421u);
	sh.q16 = q;
	__dmb();
	sh.on = 1;
	mg_log("mic: listening along, %lu Hz, gain %lu", (unsigned long)sh.hz, (unsigned long)g);
}

static void share_close(void)
{
	if (!sh.on) return;
	sh.on = 0;
	__dmb();
	while (sh.busy) svcSleepThread(200000);
	svcUnmapProcessMemoryEx(CUR_PROCESS_HANDLE, SHARE_VA, sh.size);
	svcCloseHandle(sh.proc);
}

// -------------------------------------------------------------------- thread
static void poll(void)
{
	if (!mine) {
		sh.busy = 1;
		__dmb();
		// once it stops sampling, the program may free its buffer: check every time
		if (sh.on && (MIC_CNT & CNT_SETUP) == sh.cnt) share_poll(); else pad(0);
		__dmb();
		sh.busy = 0;
		return;
	}
	u16 c = MIC_CNT;
	if ((c & CNT_SETUP) != CNT_MINE) { mine = 0; return; }      // a program took it: hands off
	bool over = c & 0x0800;
	for (int i = 0; i < 64 && !(c & 0x0100); i++, c = MIC_CNT) put(fade(MIC_FIFO));
	if (!over) pad(LAG);
	else if ((MIC_CNT & CNT_SETUP) == CNT_MINE) { arm(); pad(0); }
}

static void mic_thread(void *arg)
{
	(void)arg;
	while (run) { poll(); svcSleepThread(500000); }     // the FIFO holds 2 ms
}

// Called often from the main loop: decides whose turn it is.
void mic_step(void)
{
	static u64 next_jack;
	if (!run) return;
	if (svcGetSystemTick() >= next_jack) {
		next_jack = svcGetSystemTick() + SYSCLOCK_ARM11;
		jackmic_step(want_mic);
	}
	if (mine) return;
	u16 c = MIC_CNT & CNT_SETUP;
	u64 now = svcGetSystemTick();
	if (c & CNT_ON) {
		free_at = 0;
		gain_back();
		if (sh.on && sh.cnt != c) share_close();
		if (!sh.on) {
			u32 front = hw_front_applet();
			if (front == 0x300 || front == 0) shy_tid = hw_app_tid();
		}
		share_open(c);
		return;
	}
	share_close();
	if (!free_at) { free_at = now; if (fresh || shy_tid) return; }
	if ((fresh || shy_tid) && now - free_at < SYSCLOCK_ARM11 / 2) return;
	if (shy_tid) {
		if (hw_app_tid() == shy_tid) { free_at = now; return; }
		shy_tid = 0;
	}
	gain_set = false;
	power_and_gain();
	if (MIC_CNT & CNT_ON) return;
	free_at = 0;
	fresh = 0;
	arm();
	__dmb();
	mine = 1;
}

// ---------------------------------------------------------------- interface
bool mic_setup(void) { return (buf = big_alloc(BUF)) != NULL; }

bool mic_start(void)
{
	wpos = rpos = 0; fresh = 0; mine = 0; free_at = 0; gain_set = false;
	memset((void *)&sh, 0, sizeof sh);
	t0 = svcGetSystemTick();
	run = 1;
	thread = threadCreate(mic_thread, NULL, 0x800, 0x10, 1, false);
	if (!thread) thread = threadCreate(mic_thread, NULL, 0x800, 0x18, 1, false);
	if (!thread) run = 0;
	mic_step();
	return run;
}

void mic_stop(void)
{
	if (!run) return;
	run = 0;
	threadJoin(thread, U64_MAX);
	threadFree(thread);
	thread = NULL;
	share_close();
	if (mine && (MIC_CNT & CNT_SETUP) == CNT_MINE) { MIC_CNT = 0; MIC_CNT = 0x1000; MIC_CNT = 0; }
	mine = 0;
	gain_back();
	jackmic_release();
}

void mic_teardown(void) { mic_stop(); buf = NULL; }
void mic_set_gain(int g) { want_gain = g; }
void mic_want(int choice) { want_mic = (MicChoice)choice; }
void mic_discard(void) { rpos = wpos; }

int mic_read(s16 *dst, int max)
{
	u32 w = wpos;
	__dmb();
	if (w - rpos > BUF - 2048) rpos = w - (BUF - 2048);
	int n = (int)((w - rpos) / 2);
	if (n > max) n = max;
	for (int i = 0; i < n; i++, rpos += 2) dst[i] = *(s16 *)(buf + rpos % BUF);
	return n;
}
