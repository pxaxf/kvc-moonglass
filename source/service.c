// The way of running a module through Luma3DS ("Enable loading external FIRMs
// and modules" plus pm:app) is the one 3DS Recorder uses
// (github.com/BolgarMaxym97/3ds-recorder, MIT, (C) 2026 BolgarMaxym97).
#include "service.h"
#include "config.h"
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

Result svcControlService(u32 op, ...);

static bool process_exists(u64 want)
{
	u32 pids[64];
	s32 n = 0;
	if (R_FAILED(svcGetProcessList(&n, pids, 64))) return false;
	for (s32 i = 0; i < n; i++) {
		Handle h;
		s64 tid = 0;
		if (R_FAILED(svcOpenProcess(&h, pids[i]))) continue;
		Result r = svcGetProcessInfo(&tid, h, 0x10001);
		svcCloseHandle(h);
		if (R_SUCCEEDED(r) && (u64)tid == want) return true;
	}
	return false;
}

static bool luma(s64 *version)
{
	*version = 0;
	return R_SUCCEEDED(svcGetSystemInfo(version, 0x10000, 0)) && *version != 0;
}

bool service_running(void)
{
	s64 v;
	return luma(&v) && process_exists(CAST_MODULE_TID);
}

static Result with_pm(bool launch)
{
	Result r = pmAppInit();
	bool borrowed = R_FAILED(r);                 // the HOME Menu can hold every session
	if (borrowed) r = svcControlService(0, pmAppGetSessionHandle(), "pm:app");
	if (R_FAILED(r)) return r;
	if (launch) {
		const FS_ProgramInfo info = { .programId = CAST_MODULE_TID, .mediaType = MEDIATYPE_NAND };
		// with its dependencies, or Luma3DS ends the network service when this app closes
		r = PMAPP_LaunchTitle(&info, PMLAUNCHFLAG_LOAD_DEPENDENCIES);
	} else r = PMAPP_TerminateTitle(CAST_MODULE_TID, 3000000000ull);
	if (borrowed) svcCloseHandle(*pmAppGetSessionHandle()); else pmAppExit();
	return r;
}

bool service_stop(void)
{
	if (!service_running()) return true;
	with_pm(false);
	for (int i = 0; i < 60; i++) {
		if (!service_running()) return true;
		svcSleepThread(100000000);
	}
	return false;
}

static bool same_files(const char *a, const char *b)
{
	static u8 x[4096], y[4096];
	FILE *f = fopen(a, "rb"), *g = fopen(b, "rb");
	bool same = f && g;
	while (same) {
		size_t n = fread(x, 1, sizeof x, f), m = fread(y, 1, sizeof y, g);
		same = n == m && !memcmp(x, y, n) && !ferror(f) && !ferror(g);
		if (!n) break;
	}
	if (f) fclose(f);
	if (g) fclose(g);
	return same;
}

// Written beside the old file, compared, then put in its place: a cut-off copy
// must never be what Luma loads.
static bool install(void)
{
	static const char src[] = "romfs:/module.cxi", dst[] = "sdmc:" CAST_MODULE_FILE, tmp[] = "sdmc:" CAST_MODULE_FILE ".new";
	static u8 buf[8192];
	mkdir("sdmc:/luma", 0777);
	mkdir("sdmc:/luma/sysmodules", 0777);
	remove(tmp);
	FILE *in = fopen(src, "rb"), *out = fopen(tmp, "wb");
	bool ok = in && out;
	for (size_t n; ok && (n = fread(buf, 1, sizeof buf, in)); ) ok = fwrite(buf, 1, n, out) == n;
	if (in) { ok = ok && !ferror(in); fclose(in); }
	if (out && fclose(out)) ok = false;
	ok = ok && same_files(src, tmp);
	if (ok) { remove(dst); ok = rename(tmp, dst) == 0; }
	if (!ok) remove(tmp);
	return ok;
}

const char *service_start(void)
{
	s64 v, on = 0, sd = 1;
	if (!luma(&v)) return "This needs the Luma3DS custom firmware.";
	if (((u32)v >> 8) < (13u << 16 | 2u << 8)) return "Please update Luma3DS to 13.2 or newer.";
	if (R_FAILED(svcGetSystemInfo(&on, 0x10000, 3)) || !(on >> 1 & 1))
		return "Luma: turn on \"loading external FIRMs\" first.";
	if (R_SUCCEEDED(svcGetSystemInfo(&sd, 0x10000, 0x203)) && !sd)
		return "Luma must start from the SD card (boot.firm).";
	if (!same_files("romfs:/module.cxi", "sdmc:" CAST_MODULE_FILE)) {
		if (!service_stop()) return "The old version did not stop. Restart the 3DS.";
		if (!install()) return "Could not write to the SD card.";
	}
	if (service_running()) return NULL;
	remove(CAST_STATUS);
	Result r = with_pm(true);
	if (R_SUCCEEDED(r)) return NULL;
	static char msg[48];
	snprintf(msg, sizeof msg, "Could not start it (%08lX).", (unsigned long)r);
	return msg;
}
