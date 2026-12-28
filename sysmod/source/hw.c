// The method for reading screens and sound, finding the application, and the limits it
// respects, come from 3DS Recorder (github.com/BolgarMaxym97/3ds-recorder, MIT,
// (C) 2026 BolgarMaxym97), where each of these checks was learned on real consoles.
#include "hw.h"
#include <string.h>

#define REG32(a)   (*(volatile u32 *)(a))
#define PDC(s)     (0x1EF00400u + 0x100u * (s))
#define VRAM_PA    0x18000000u
#define VRAM_VA    0x1F000000u
#define VRAM_SIZE  0x00600000u
#define DSP_FINAL(r) (0x1FF50000u + 0x20000u * (r) + 0xA80u)
#define DSP_BYTES  640u

bool hw_new3ds;
static u32 own_pid, app_pid, app_base;
static u32 bad_pa;                      // a buffer the kernel refused
static u64 bad_until;
static bool ptm;

void hw_init(void)
{
	s64 n = 0;
	svcGetSystemInfo(&n, 0x10000, 0x201);
	hw_new3ds = n != 0;
	svcGetProcessId(&own_pid, CUR_PROCESS_HANDLE);
	ptm = R_SUCCEEDED(ptmuInit());
}

bool hw_lid_open(void) { u8 o = 1; return !ptm || R_FAILED(PTMU_GetShellState(&o)) || o; }
int  hw_battery(void)  { u8 l = 0; return ptm && R_SUCCEEDED(PTMU_GetBatteryLevel(&l)) ? l : 0; }

static bool is_vram(u32 pa) { return pa >= VRAM_PA && pa < VRAM_PA + VRAM_SIZE; }
static u32 shown(int s) { return (REG32(PDC(s) + 0x78) & 1) ? REG32(PDC(s) + 0x6C) : REG32(PDC(s) + 0x68); }

FbInfo hw_fb(int s)
{
	FbInfo f = {0};
	static const u8 bpp[5] = { 4, 3, 2, 2, 2 };
	u32 pa = shown(s), other = shown(!s), fmt = REG32(PDC(s) + 0x70), stride = REG32(PDC(s) + 0x90);
	if ((fmt & 7) > 4) return f;                                    // registers half set up
	u32 b = bpp[fmt & 7];
	if (stride < 240 * b || stride > 240 * 8 || (stride & 7)) return f;
	if (pa == other && !is_vram(pa)) return f;                      // a game still starting
	f.pa = pa; f.fmt = fmt & 7; f.stride = stride;
	f.cols = s ? 320 : (fmt & 0x60) == 0 ? 800 : 400;               // 800: wide mode
	return f;
}

// Calls back for every process until it returns true.
static bool each_process(bool (*fn)(u32 pid, u64 tid, void *), void *arg)
{
	u32 pids[64];
	s32 n = 0;
	if (R_FAILED(svcGetProcessList(&n, pids, 64))) return false;
	for (s32 i = n - 1; i >= 0; i--) {
		Handle h;
		s64 t = 0;
		if (pids[i] == own_pid || R_FAILED(svcOpenProcess(&h, pids[i]))) continue;
		if (R_FAILED(svcGetProcessInfo(&t, h, 0x10001))) t = 0;
		svcCloseHandle(h);                                      // never keep it: that blocks its exit
		if (fn(pids[i], (u64)t, arg)) return true;
	}
	return false;
}

static bool is_app(u64 tid) { u32 hi = (u32)(tid >> 32); return hi == 0x00040000 || hi == 0x00040010 || hi == 0x00040002; }
static bool is_home(u64 tid)
{
	static const u32 low[] = { 0x8202, 0x8F02, 0x9802, 0xA102, 0xA902, 0xB102 };
	for (unsigned i = 0; i < 6; i++) if (tid == (0x0004003000000000ull | low[i])) return true;
	return false;
}
static bool match_app(u32 pid, u64 tid, void *arg) { if (!is_app(tid)) return false; *(u32 *)arg = pid; return true; }
static bool look(u32 pid, u64 tid, void *arg)
{
	(void)pid;
	Running *r = arg;
	if (is_app(tid)) r->app = tid;
	else if (is_home(tid)) r->home = true;
	else if ((u32)(tid >> 32) == 0x00040030) r->applet = true;
	return false;
}
Running hw_running(void) { Running r = {0}; each_process(look, &r); return r; }
void hw_forget_app(void) { app_pid = app_base = 0; }

bool hw_extended_memory(void)
{
	u8 t = *(const volatile u8 *)0x1FF80030;                        // APPMEMTYPE
	return t != 0 && t < 6;
}

// A DMA from pages that are not mapped can bring the kernel down: look first.
static bool readable(Handle p, u32 va, u32 size)
{
	u32 end = va + size;
	if (end < va) return false;
	for (int i = 0; va < end; i++) {
		MemInfo m; PageInfo g;
		if (i >= 8 || R_FAILED(svcQueryProcessMemory(&m, &g, p, va))) return false;
		if (m.state == MEMSTATE_FREE || m.state == MEMSTATE_RESERVED || !(m.perm & MEMPERM_READ) ||
		    m.base_addr + m.size <= va) return false;
		va = m.base_addr + m.size;
	}
	return true;
}

static bool finish(Handle dma, u8 *dst, u32 size)
{
	Result r = svcWaitSynchronization(dma, 100000000LL);
	if (r != 0) svcStopDma(dma);
	svcCloseHandle(dma);
	svcInvalidateProcessDataCache(CUR_PROCESS_HANDLE, (u32)dst, size);
	return r == 0;
}

bool hw_fb_copy(const FbInfo *f, u8 *dst, u32 size)
{
	DmaConfig cfg;
	dmaConfigInitDefault(&cfg);
	cfg.flags = 0;
	Handle dma = 0;

	if (is_vram(f->pa)) {
		if (f->pa + size > VRAM_PA + VRAM_SIZE) return false;
		if (R_FAILED(svcStartInterProcessDma(&dma, CUR_PROCESS_HANDLE, (u32)dst, CUR_PROCESS_HANDLE,
		                                     VRAM_VA + (f->pa - VRAM_PA), size, &cfg))) return false;
		return finish(dma, dst, size);
	}

	// main memory: only what belongs to the running application
	u8  type = *(const volatile u8 *)0x1FF80030;
	u32 app_size = *(const volatile u32 *)0x1FF80040;
	if (type == 6 && app_size < 0x07C00000u) app_size = 0x07C00000u;
	if (type == 7 && app_size < 0x0B200000u) app_size = 0x0B200000u;
	if (f->pa < 0x20000000u || f->pa + size < f->pa || f->pa + size > 0x20000000u + app_size) return false;
	if (f->pa == bad_pa && svcGetSystemTick() < bad_until) return false;

	if (!app_pid && !each_process(match_app, &app_pid)) return false;
	Handle app;
	if (R_FAILED(svcOpenProcess(&app, app_pid))) { hw_forget_app(); return false; }
	static const u32 bases[2] = { 0x14000000u, 0x30000000u };       // linear memory, old and new layout
	Result r = -1;
	for (int i = 0; i < 2 && R_FAILED(r); i++) {
		u32 base = app_base ? app_base : bases[i], va = base + (f->pa - 0x20000000u);
		if (readable(app, va, size)) {
			r = svcStartInterProcessDma(&dma, CUR_PROCESS_HANDLE, (u32)dst, app, va, size, &cfg);
			if (R_SUCCEEDED(r)) app_base = base;
		}
		if (app_base) break;
	}
	svcCloseHandle(app);
	if (R_FAILED(r)) {
		bad_pa = f->pa;
		bad_until = svcGetSystemTick() + SYSCLOCK_ARM11 / 2;
		hw_forget_app();
		return false;
	}
	return finish(dma, dst, size);
}

// The sound: two places in the DSP's memory that take turns, each holding the last
// 160 samples as they go to the speakers. Only read while the DSP runs.
bool hw_dsp_on(void) { return (*(const volatile u8 *)0x1EC41230u & 3) == 3; }
void hw_dsp_read(int r, u32 *dst)
{
	u32 at = DSP_FINAL(r), from = at & ~31u;
	svcInvalidateProcessDataCache(CUR_PROCESS_HANDLE, from, ((at + DSP_BYTES + 31) & ~31u) - from);   // stale otherwise
	const volatile u32 *s = (const volatile u32 *)at;
	for (u32 i = 0; i < DSP_BYTES / 4; i++) dst[i] = s[i];
}
