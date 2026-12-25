// KvC Moonfix: puts right what makes a modded Pokemon Ultra Moon crash.
#include "fix.h"
#include "ui.h"
#include "bg_bin.h"
#include <3ds.h>
#include <dirent.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/statvfs.h>

// boot.firm of Luma3DS 13.5; the Makefile checks the same value
static const uint8_t LUMA_SHA[32] = {
	0x0d,0x56,0x3f,0xcb,0x82,0xf0,0x66,0x47,0x4b,0xa7,0x83,0x9b,0x2b,0xe3,0x14,0x82,
	0x9d,0xde,0x20,0xd4,0x73,0x29,0x00,0x65,0x21,0x0c,0x25,0x5f,0x7d,0xda,0x7e,0xd9 };

static UiState u;
static char val[ROWS][64];
static bool dirty_luma, ran;
static uint32_t luma;

static void logf_(const char *f, ...)
{
	FILE *l = fopen("sdmc:/3ds/moonfix/log.txt", "a");
	if (!l) return;
	va_list a; va_start(a, f); vfprintf(l, f, a); va_end(a);
	fputc('\n', l);
	fclose(l);
}
static void list(const char *dir)
{
	DIR *d = opendir(dir);
	if (!d) { logf_("%s: not there", dir); return; }
	logf_("%s:", dir);
	int n = 0;
	for (struct dirent *e; (e = readdir(d)) && n < 40; n++) logf_("  %s", e->d_name);
	closedir(d);
}

// ------------------------------------------------------- Luma3DS
static uint32_t luma_version(void)
{
#ifdef TEST_LUMA
	return TEST_LUMA;                                // the emulator has no Luma3DS
#endif
	s64 v = 0;
	return R_SUCCEEDED(svcGetSystemInfo(&v, 0x10000, 0)) ? (uint32_t)v >> 8 : 0;
}

// The switch of Rosalina's "Plugin Loader" line. -1 = this Luma3DS has none.
static int loader(int set)
{
	Handle h;
	if (R_FAILED(svcConnectToPort(&h, "plg:ldr"))) return -1;
	u32 *c = getThreadCommandBuffer();
	int r = -1;
	if (set >= 0) {
		c[0] = IPC_MakeHeader(3, 1, 0);
		c[1] = (u32)set;
		if (R_FAILED(svcSendSyncRequest(h))) goto out;
	}
	c[0] = IPC_MakeHeader(2, 0, 0);
	if (R_SUCCEEDED(svcSendSyncRequest(h)) && R_SUCCEEDED((Result)c[1])) r = c[2] & 0xFF ? 1 : 0;
out:
	svcCloseHandle(h);
	return r;
}

// ------------------------------------------------------- screens
static void draw(void)
{
	ui_draw_top((Surface){ (u16 *)gfxGetFramebuffer(GFX_TOP, GFX_LEFT, NULL, NULL), 400 }, &u);
	ui_draw_bottom((Surface){ (u16 *)gfxGetFramebuffer(GFX_BOTTOM, GFX_LEFT, NULL, NULL), 320 }, &u);
	gfxFlushBuffers();
	gfxSwapBuffers();
	gspWaitForVBlank();
}
static void row(int i, const char *name, Mark m, const char *f, ...)
{
	va_list a; va_start(a, f); vsnprintf(val[i], sizeof val[i], f, a); va_end(a);
	u.row[i].name = name; u.row[i].value = val[i]; u.row[i].mark = m;
}
static void say(const char *head, const char *a, const char *b, const char *c, const char *d, const char *e, const char *f)
{
	u.head = head;
	const char *l[6] = { a, b, c, d, e, f };
	memcpy(u.line, l, sizeof l);
}
static void ver(char *o, uint32_t v)
{
	if (v & 0xFF) sprintf(o, "%lu.%lu.%lu", (unsigned long)(v >> 16), (unsigned long)(v >> 8 & 0xFF), (unsigned long)(v & 0xFF));
	else sprintf(o, "%lu.%lu", (unsigned long)(v >> 16), (unsigned long)(v >> 8 & 0xFF));
}
static unsigned long free_mb(void)
{
	struct statvfs s;
	return statvfs("sdmc:/", &s) ? 0 : (unsigned long)((u64)s.f_bsize * s.f_bfree >> 20);
}
static void show_switches(void)
{
	State p = fix_plugins(), m = fix_mods();
	int l = loader(-1);
	if (l < 0) row(1, "Plugin Loader", M_IDLE, "not in this Luma3DS");
	else row(1, "Plugin Loader", !l && ran ? M_GOOD : l ? M_TODO : M_IDLE, l ? "on" : "off");
	row(2, "Ultra Moon plugins", p == ST_FOUND ? M_TODO : p == ST_OFF ? M_GOOD : M_IDLE, p == ST_FOUND ? "active" : p == ST_OFF ? "set aside" : "none found");
	row(3, "Ultra Moon mods",    m == ST_FOUND ? M_TODO : m == ST_OFF ? M_GOOD : M_IDLE, m == ST_FOUND ? "active" : m == ST_OFF ? "set aside" : "none found");
	u.plugins = p == ST_OFF ? "X  Plugins back" : NULL;
	u.mods    = m == ST_OFF ? "Y  Mods back" : NULL;
}

static void look(void)
{
	char v[16]; ver(v, luma);
	switch (fix_luma_check(luma)) {
	case LU_DONE:     row(0, "Luma3DS", M_TODO, "%s, update to " NEW_LUMA_STR, v); break;
	case LU_CURRENT:  row(0, "Luma3DS", M_GOOD, "%s, up to date", v); break;
	case LU_TOO_OLD:  row(0, "Luma3DS", M_BAD, "%s, follow 3ds.hacks.guide", v); break;
	case LU_NOT_LUMA: row(0, "Luma3DS", M_IDLE, "%s, other boot loader", v); break;
	default:          row(0, "Luma3DS", M_BAD, "version unknown"); break;
	}
	show_switches();
	row(4, "SD card", M_IDLE, "%lu MB free", free_mb());
	u.main = "A  Run the fixes";
	u.progress = -1;
	say("Ultra Moon repair", "Press A. Nothing is deleted:",
	    "- the Plugin Loader is switched off",
	    "- Ultra Moon's plugins and mods are set aside",
	    "- Luma3DS is updated if it is old (backup kept)",
	    "- 32 MB are written to the SD card and checked",
	    "Your save is not touched.  START: exit");
}

static bool busy(int p) { u.progress = p; if (p % 4 == 0 || p == 100) draw(); return aptMainLoop(); }

static void run(void)
{
	aptSetHomeAllowed(false);
	aptSetSleepAllowed(false);
	u.plugins = u.mods = NULL;
	u.main = "Setting plugins and mods aside"; busy(0);
	bool bad = false;
	int l = loader(-1);
	if (l == 1) l = loader(0);
	int p = fix_set_plugins(false), m = fix_set_mods(false);
	logf_("loader %d, plugins %d, mods %d", l, p, m);
	ran = true;
	show_switches();
	u.plugins = u.mods = NULL;
	if (l == 1) { u.row[1].mark = M_BAD; bad = true; }
	if (p < 0)  { row(2, "Ultra Moon plugins", M_BAD, "could not be renamed"); bad = true; }
	if (m < 0)  { row(3, "Ultra Moon mods", M_BAD, "could not be renamed"); bad = true; }

	unsigned long mb = free_mb();
	SdResult sd = SD_SKIPPED;
	if (mb >= 96) { u.main = "Checking the SD card"; busy(0); sd = fix_sd_test(32, busy); }
	logf_("sd %d, %lu MB free", sd, mb);
	row(4, "SD card", sd == SD_OK ? M_GOOD : sd == SD_SKIPPED && mb >= 96 ? M_IDLE : M_BAD,
	    sd == SD_OK ? "32 MB written and read back" : sd == SD_SKIPPED ? mb < 96 ? "almost full" : "not checked" : sd == SD_BAD ? "READ ERRORS" : "WRITE ERROR");
	if (sd == SD_BAD || sd == SD_WRITE || mb < 96) bad = true;

	// Never write the boot file to a card that has just failed.
	if (sd == SD_OK && !dirty_luma) {
		u.main = "Checking Luma3DS"; busy(50);
		LumaResult r = fix_luma_update(luma, "romfs:/boot.firm", LUMA_SHA);
		logf_("luma %d", r);
		if (r == LU_DONE) { row(0, "Luma3DS", M_GOOD, NEW_LUMA_STR " after the restart"); dirty_luma = true; }
		else if (r == LU_BAD_COPY || r == LU_WRITE) { row(0, "Luma3DS", M_BAD, "update failed, old one kept"); bad = true; }
		else if (r == LU_TOO_OLD || r == LU_UNKNOWN) bad = true;
	}
	svcSleepThread(2000000000LL);                    // Rosalina saves its setting in the background
	u.progress = -1;
	u.main = "A  Restart the 3DS";
	if (bad)
		say("Done, but look at the red lines", "Everything else was carried out.",
		    "SD card in red: copy it to a computer soon and",
		    "test it there (H2testw or F3), then replace it.",
		    "The details are in /3ds/moonfix/log.txt", NULL, "Press A to restart, then try Ultra Moon.");
	else
		say("Done", "Press A to restart, then try Ultra Moon.", NULL,
		    "If the Luma3DS menu appears, press START there.",
		    "If the game runs, open Moonfix again and put your",
		    "mods and plugins back one at a time (Y and X).",
		    "The one that brings the crash back is to blame.");
	show_switches();
	if (l == 1) u.row[1].mark = M_BAD;
	if (p < 0) row(2, "Ultra Moon plugins", M_BAD, "could not be renamed");
	if (m < 0) row(3, "Ultra Moon mods", M_BAD, "could not be renamed");
	u.plugins = u.mods = NULL;
	aptSetSleepAllowed(true);
	aptSetHomeAllowed(true);
}

static void restart(void)
{
	u.main = "Restarting"; u.progress = 100; draw();
	if (R_SUCCEEDED(ptmSysmInit())) { PTMSYSM_RebootAsync(0); ptmSysmExit(); svcSleepThread(3000000000LL); }
	APT_HardwareResetAsync();
	svcSleepThread(3000000000LL);
	u.main = "Hold POWER to switch off"; draw();
}

static void back(bool plugins)
{
	int n = plugins ? fix_set_plugins(true) : fix_set_mods(true);
	if (plugins && n > 0) loader(1);
	logf_("%s back: %d", plugins ? "plugins" : "mods", n);
	show_switches();
	if (n > 0) say(plugins ? "Plugins are active again" : "Mods are active again", "Leave with START and try Ultra Moon.", NULL,
	               "If it crashes now, this is the cause:", "open Moonfix and press A to set it aside again,",
	               "then get a version made for Ultra Moon", plugins ? "and for your Luma3DS." : "(not Sun, Moon or Ultra Sun).");
	else       say("Nothing was changed", "Another version is already in place, or the", "SD card could not be written.", NULL, NULL, NULL, NULL);
}

int main(void)
{
	gfxInit(GSP_RGB565_OES, GSP_RGB565_OES, false);
	gfxSet3D(false);
	romfsInit();
	osSetSpeedupEnable(true);
	mkdir("sdmc:/3ds", 0777);
	mkdir("sdmc:/3ds/moonfix", 0777);
	ui_set_backdrop((const uint16_t *)bg_bin);
	u.version = "Version " VERSION;
	luma = luma_version();
	logf_("---- Moonfix " VERSION ", Luma3DS %06lx, kernel %08lx", (unsigned long)luma, (unsigned long)osGetKernelVersion());
	list("sdmc:/luma/plugins/" TITLE_ID);
	list("sdmc:/luma/titles/" TITLE_ID);
	list("sdmc:/luma/sysmodules");
	look();
	bool redraw = true;
	while (aptMainLoop()) {
		if (redraw) { draw(); draw(); redraw = false; }
		gspWaitForVBlank();
		hidScanInput();
		u32 k = hidKeysDown();
		Button b = BTN_NONE;
		if (k & KEY_TOUCH) { touchPosition t; hidTouchRead(&t); b = ui_hit(t.px, t.py); }
		if (k & KEY_START) break;
		if (k & KEY_A || b == BTN_MAIN) { if (ran) restart(); else run(); redraw = true; }
		else if ((k & KEY_X || b == BTN_PLUGINS) && u.plugins) { back(true); redraw = true; }
		else if ((k & KEY_Y || b == BTN_MODS) && u.mods)       { back(false); redraw = true; }
	}
	romfsExit();
	gfxExit();
	return 0;
}
