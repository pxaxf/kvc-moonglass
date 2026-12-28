// The way of running a module through Luma3DS ("Enable loading external FIRMs
// and modules" plus pm:app) is the one 3DS Recorder uses
// (github.com/BolgarMaxym97/3ds-recorder, MIT, (C) 2026 BolgarMaxym97).
#include "service.h"
#include "config.h"
#include "luma_ini.h"
#include <dirent.h>
#include <stdio.h>
#include <strings.h>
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

static bool option_on(void)
{
	s64 on = 0;
	return R_SUCCEEDED(svcGetSystemInfo(&on, 0x10000, 3)) && (on >> 1 & 1);
}

static const char *luma_fit(void)            // NULL, or why this Luma3DS cannot run the module
{
	s64 v, sd = 1;
#ifdef CAST_APP_TEST
	(void)v; (void)sd;
	return NULL;                             // an emulator has no Luma3DS
#else
	if (!luma(&v)) return "This needs the Luma3DS custom firmware.";
	if (((u32)v >> 8) < (13u << 16 | 2u << 8)) return "Please update Luma3DS to 13.2 or newer.";
	if (R_SUCCEEDED(svcGetSystemInfo(&sd, 0x10000, 0x203)) && !sd)
		return "Luma must start from the SD card (boot.firm).";
	return NULL;
#endif
}

bool luma_needs_option(void) { return !luma_fit() && !option_on(); }

// The option also makes Luma load firmware and system modules that were put on the card
// long ago. Those could keep the console from starting: then nothing is changed.
static const char *left_over(void)
{
	static const char *const firm[] = { "native.firm", "twl.firm", "agb.firm", "safe.firm", "sysupdater.firm" };
	static const char *const known[] = { "0004013000F4BC02.cxi", "0004013000F4B502.cxi", "0004013000F1D302.cxi" };   // Mooncast, Moonglass, 3DS Recorder
	static char msg[64];
	struct stat st;
	for (int i = 0; i < 5; i++) {
		char p[48];
		snprintf(p, sizeof p, "sdmc:/luma/%s", firm[i]);
		if (stat(p, &st) == 0) { snprintf(msg, sizeof msg, "Not changed: remove /luma/%s first.", firm[i]); return msg; }
	}
	DIR *d = opendir("sdmc:/luma/sysmodules");
	const char *r = NULL;
	for (struct dirent *e; d && !r && (e = readdir(d)); ) {
		const char *dot = strrchr(e->d_name, '.');
		bool ok = !dot || strcasecmp(dot, ".cxi");
		for (int i = 0; i < 3; i++) ok |= !strcasecmp(e->d_name, known[i]);
		if (!ok) { snprintf(msg, sizeof msg, "First remove luma/sysmodules/%.20s", e->d_name); r = msg; }
	}
	if (d) closedir(d);
	return r;
}

// Changes one digit in /luma/config.ini, after a copy to config_before_mooncast.ini.
// Luma3DS reads the file when the console starts.
const char *luma_switch_on(void)
{
	static const char ini[] = "sdmc:/luma/config.ini", copy[] = "sdmc:/luma/config_before_mooncast.ini";
	static char t[0x2400], again[0x2400];
	const char *why = luma_fit();
	if (!why) why = left_over();
	if (why) return why;
	if (!same_files("romfs:/module.cxi", "sdmc:" CAST_MODULE_FILE) && !install()) return "Could not write to the SD card.";

	FILE *f = fopen(ini, "rb");
	size_t n = f ? fread(t, 1, sizeof t, f) : 0;
	bool ok = f && !ferror(f);
	if (f) fclose(f);
	long at = ok && n && n < sizeof t ? luma_ini_find(t, n) : -1;
	if (at < 0) return "Not found in config.ini. Hold SELECT at start.";
	if (t[at] == '1') return NULL;                       // written before, only the restart is missing

	f = fopen(copy, "wb");
	ok = f && fwrite(t, 1, n, f) == n;
	if (f && fclose(f)) ok = false;
	if (!ok || !same_files(ini, copy)) return "No copy could be made, nothing changed.";

	t[at] = '1';
	f = fopen(ini, "r+b");
	ok = f && fseek(f, at, SEEK_SET) == 0 && fputc('1', f) == '1';
	if (f && fclose(f)) ok = false;
	f = fopen(ini, "rb");
	size_t m = f ? fread(again, 1, sizeof again, f) : 0;
	if (f) fclose(f);
	return ok && m == n && !memcmp(t, again, n) ? NULL : "Writing failed. Do not restart, check the card.";
}

const char *service_start(void)
{
	const char *why = luma_fit();
	if (why) return why;
	if (!option_on()) return NULL;                       // the app offers to switch it on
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
