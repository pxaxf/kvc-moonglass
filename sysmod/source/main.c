// KvC Mooncast, background module: shows the 3DS's screens and sound on a PC while games,
// the HOME Menu or other apps are in front. The app copies it to the SD card and Luma3DS
// runs it. Idle it keeps about 0.6 MB and looks for a caller 20 times a second.
//
// Start-up, memory and shutdown follow 3DS Recorder's module
// (github.com/BolgarMaxym97/3ds-recorder, MIT, (C) 2026 BolgarMaxym97).
#include <3ds.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include "cast.h"
#include "config.h"
#include "hw.h"
#include "net.h"
#include "sound.h"

#define MB          (1024u * 1024u)
#define KEEP_FREE   (8u * MB)             // the HOME Menu takes about 6 MB when it opens
#define SOC_VA      0x0B000000u
#define BIG_VA      0x0C000000u

Result svcControlMemoryUnsafe(u32 *out, u32 addr, u32 size, MemOp op, MemPerm perm);

// ------------------------------------------------------------------- start-up
#ifndef CAST_TEST
#define HEAP (256u * 1024u)
extern char *fake_heap_start, *fake_heap_end;
extern u32 __ctru_heap, __ctru_heap_size, __ctru_linear_heap, __ctru_linear_heap_size;
void __sync_init(void);
void __sync_fini(void);
void __system_initSyscalls(void);
void __libc_init_array(void);
void __libc_fini_array(void);

static bool take(u32 at, u32 size)
{
	u32 out;
	return R_SUCCEEDED(svcControlMemoryUnsafe(&out, at, size, (MemOp)(MEMOP_ALLOC | MEMOP_REGION_SYSTEM),
	                                          (MemPerm)(MEMPERM_READ | MEMPERM_WRITE)));
}

void __system_allocateHeaps(void)
{
	__ctru_heap = 0x08000000; __ctru_heap_size = HEAP;
	__ctru_linear_heap = 0;   __ctru_linear_heap_size = 0;
	take(__ctru_heap, HEAP);
	fake_heap_start = (char *)__ctru_heap;
	fake_heap_end = fake_heap_start + HEAP;
}

void __appInit(void)
{
	while (srvInit() == (Result)0xD88007FA) svcSleepThread(500000);
	srvSetBlockingPolicy(true);           // a full service fails instead of blocking for ever
	fsInit();
	archiveMountSdmc();
}

void __appExit(void) { ptmSysmExit(); archiveUnmountAll(); fsExit(); srvExit(); }

void initSystem(void (*ret)(void))
{
	(void)ret;
	__sync_init();
	__system_initSyscalls();
	__system_allocateHeaps();
	__appInit();
	__libc_init_array();
}

void __ctru_exit(int rc)
{
	(void)rc;
	__libc_fini_array();
	__appExit();
	__sync_fini();
	svcExitProcess();
}

static u32 big_top = BIG_VA;
void *big_alloc(u32 size)
{
	size = (size + 0xFFF) & ~0xFFFu;
	if (osGetMemRegionFree(MEMREGION_SYSTEM) < size + KEEP_FREE) return NULL;
	u32 at = big_top;
	if (!take(at, size)) return NULL;
	big_top += size;
	return (void *)at;
}
void big_free_all(void)
{
	u32 out;
	if (big_top > BIG_VA) svcControlMemoryUnsafe(&out, BIG_VA, big_top - BIG_VA, MEMOP_FREE, (MemPerm)0);
	big_top = BIG_VA;
}
void *soc_alloc(u32 size) { return take(SOC_VA, size) ? (void *)SOC_VA : NULL; }
#endif

// ------------------------------------------------------------------------ log
static LightLock log_lock;
void mc_log(const char *fmt, ...)
{
	LightLock_Lock(&log_lock);
	FILE *f = fopen(CAST_LOG, "a");
	if (f) {
		time_t t = time(NULL);
		struct tm m;
		gmtime_r(&t, &m);
		fprintf(f, "%02d-%02d %02d:%02d:%02d ", m.tm_mon + 1, m.tm_mday, m.tm_hour, m.tm_min, m.tm_sec);
		va_list a;
		va_start(a, fmt);
		vfprintf(f, fmt, a);
		va_end(a);
		fputc('\n', f);
		fclose(f);
	}
	LightLock_Unlock(&log_lock);
}

// ------------------------------------------------------- the notification LED
static bool ptm_ok, shutting_down;
static void led(u8 r, u8 g, u8 b)
{
	if (!ptm_ok || shutting_down) return;
	u32 *c = getThreadCommandBuffer();
	u8 p[100];
	memset(p, 0, 4);
	p[0] = 0x10;
	memset(p + 4, r, 32); memset(p + 36, g, 32); memset(p + 68, b, 32);
	c[0] = IPC_MakeHeader(0x801, 25, 0);   // PTMSYSM:SetInfoLEDPattern
	memcpy(&c[1], p, 100);
	svcSendSyncRequest(*ptmSysmGetSessionHandle());
}

static void tell_app(int state, u32 ip)
{
	FILE *f = fopen(CAST_STATUS, "w");
	if (f) { fprintf(f, "%d %lu\n", state, (unsigned long)ip); fclose(f); }
}

// ------------------------------------------------------------------ main loop
int main(void)
{
	LightLock_Init(&log_lock);
#ifdef CAST_TEST
	extern void test_init(void);
	test_init();
#endif
	hw_init();
	ptm_ok = R_SUCCEEDED(ptmSysmInit());
	mkdir("sdmc:/3ds", 0777);
	mkdir(CAST_DIR, 0777);
	struct stat st;
	if (stat(CAST_LOG, &st) == 0 && st.st_size > 65536) remove(CAST_LOG);
	Settings set = { 0, 1 };
	settings_load(&set);
	mc_log("module " MC_VERSION " started, %s 3DS", hw_new3ds ? "New" : "Old");

	Handle notes = 0;
	if (R_SUCCEEDED(srvEnableNotification(&notes))) {
		static const u16 ids[] = { 0x100, 0x108, 0x10C, 0x213, 0x214 };   // end, power-off, program starts, lid open, closed
		for (unsigned i = 0; i < sizeof ids / sizeof *ids; i++) srvSubscribe(ids[i]);
	}
	sound_init();
	cast_init();
	net_init(set.code);

	u64 next = 0, applet_gone = 0, start_quiet = 0, led_at = 0;
	int told = -1, lit = -1;
	u32 told_ip = 0;
	bool lid = true;
	for (;;) {
		// Waits here, so that a closing lid is known at once: the screens must not be read then.
		u32 note = 0;
		if (!notes) svcSleepThread(50000000);
		else if (svcWaitSynchronization(notes, 50000000) == 0 && R_FAILED(srvReceiveNotification(&note))) note = 0;
		u64 now = osGetTime();
		if (note == 0x100 || note == 0x108) {             // no more questions to anyone from here on
			shutting_down = true;
			cast_hold(ST_LID, 0);
			net_allow(false);
			if (note == 0x100) { svcSleepThread(300000000); break; }
		}
		if (shutting_down) continue;
		if (note == 0x214) { lid = false; cast_hold(ST_LID, 0); net_allow(false); }
		if (note == 0x10C) start_quiet = now + 2500;      // a program starts: let it set itself up

		int s = net_state(); u32 ip = net_ip();
		if (s != told || ip != told_ip) { told = s; told_ip = ip; tell_app(s, ip); }     // at once: the app hides its address

		if (now >= next) {
			next = now + 500;
			bool open = hw_lid_open();
			if (open != lid || note == 0x213) { lid = open; if (!open) mc_log("lid closed"); }
			Running run = hw_running();
			net_title(run.app);
			// Applets such as the browser need the memory that streaming takes; HOME Menu does not.
			if (run.applet) applet_gone = now + 1500;
			int why = !lid ? ST_LID : now < applet_gone ? ST_APPLET : now < start_quiet ? ST_STARTING
			        : !hw_new3ds && hw_extended_memory() ? ST_MEMORY : ST_OK;
			static int before = -1;
			if (why != before || why != ST_OK) cast_hold(why, 0);
			before = why;
			net_allow(lid);
			// the app may have made a new code
			bool app = run.app == CAST_APP_TID;
			static bool app_was = true;
			if ((app || app_was) && settings_load(&set)) net_code(set.code);
			app_was = app;
			net_app_open(app);

			int want = net_state() == 2 && set.light;
			if (want != lit || (want && now > led_at)) { lit = want; led_at = now + 15000; if (want) led(20, 90, 160); else led(0, 0, 0); }
		} else if (note == 0x214 || note == 0x10C) cast_hold(note == 0x214 ? ST_LID : ST_STARTING, 0);
	}
	return 0;
}
