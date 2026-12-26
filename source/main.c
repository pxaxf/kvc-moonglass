// KvC Moonfix: repairs and mods for Pokemon Ultra Moon, mods for Pokemon HeartGold.
#include "fix.h"
#include "hg.h"
#include "ui.h"
#include "../plugin/mods.h"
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

// The mod menus write to fixed places in the game's memory: right for 1.2, a crash for anything else.
#define GAME_12 0x0820
static int game_version(void)                    // -1 = could not be asked
{
#ifdef TEST_GAME
	return TEST_GAME;
#endif
	if (R_FAILED(amInit())) return -1;
	static const struct { u64 id; FS_MediaType m; } where[3] = {
		{ 0x0004000E001B5100ULL, MEDIATYPE_SD }, { 0x00040000001B5100ULL, MEDIATYPE_SD }, { 0x00040000001B5100ULL, MEDIATYPE_GAME_CARD } };
	int best = 0;
	for (int i = 0; i < 3; i++) {
		AM_TitleEntry e;
		u64 id = where[i].id;
		if (R_SUCCEEDED(AM_GetTitleInfo(where[i].m, 1, &id, &e)) && e.version > best) best = e.version;
	}
	amExit();
	return best;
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
	u.red = 0;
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
	int menu = fix_menu_installed();
	int l = loader(-1);
	if (l < 0) row(1, "Plugin Loader", M_IDLE, "not in this Luma3DS");
	else row(1, "Plugin Loader", !l && ran ? M_GOOD : l ? M_TODO : M_IDLE, l ? "on" : "off");
	row(2, "Ultra Moon plugins", p == ST_FOUND ? M_TODO : p == ST_OFF ? M_GOOD : M_IDLE, p == ST_FOUND ? menu >= 0 ? fix_menu[menu].name : "active" : p == ST_OFF ? "set aside" : "none found");
	row(3, "Ultra Moon mods",    m == ST_FOUND ? M_TODO : m == ST_OFF ? M_GOOD : M_IDLE, m == ST_FOUND ? "active" : m == ST_OFF ? "set aside" : "none found");
	u.get = "L  Choose mods and plugins";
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
	if (dirty_luma) row(0, "Luma3DS", M_GOOD, NEW_LUMA_STR " after the restart");
	show_switches();
	row(4, "SD card", M_IDLE, "%lu MB free", free_mb());
	u.main = ran ? "A  Restart the 3DS" : "A  Run the fixes";
	u.progress = -1;
	say("Ultra Moon repair", "Press A. Nothing is deleted:",
	    "- the Plugin Loader is switched off",
	    "- Ultra Moon's plugins and mods are set aside",
	    "- Luma3DS is updated if it is old (backup kept)",
	    "- 32 MB are written to the SD card and checked",
	    "Your save is not touched.  B: games  START: exit");
}

static bool busy(int p) { u.progress = p; if (p % 4 == 0 || p == 100) draw(); return aptMainLoop(); }

static void run(void)
{
	aptSetHomeAllowed(false);
	aptSetSleepAllowed(false);
	u.plugins = u.mods = u.get = NULL;
	u.main = "Setting plugins and mods aside"; busy(0);
	bool bad = false;
	int l = loader(-1);
	if (l == 1) l = loader(0);
	int p = fix_set_plugins(false), m = fix_set_mods(false);
	logf_("loader %d, plugins %d, mods %d", l, p, m);
	ran = true;
	show_switches();
	u.plugins = u.mods = u.get = NULL;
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
		    "If the game runs, open Moonfix again and add mods",
		    "one at a time: L choose mods, Y your mods, X your",
		    "plugins. The one that brings the crash is to blame.");
	show_switches();
	if (l == 1) u.row[1].mark = M_BAD;
	if (p < 0) row(2, "Ultra Moon plugins", M_BAD, "could not be renamed");
	if (m < 0) row(3, "Ultra Moon mods", M_BAD, "could not be renamed");
	u.plugins = u.mods = u.get = NULL;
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

// ------------------------------------------------------- mods and plugins
static const char *const PLUGIN_ABOUT[MENUS] = {
	"The mods ticked below, on as soon as the game starts. SELECT in the game opens the menu.",
	"By biometrix76. About 80 options and a Pokemon editor. You switch everything on in the game, with SELECT. The first start asks for a language.",
	"By semaj14. Older, no longer worked on. Options and a Pokemon viewer, with SELECT in the game. Its egg hatching option uses a doubtful address for Ultra Moon.",
};
static const struct { const char *name, *about; } HACK[] = {
	{ "Penumbra Moon", "A changed game: trainers, wild Pokemon, moves, shops. By Dio Vento, on pokecommunity.com. Copy it to /luma/titles/" TITLE_ID " and turn on Enable game patching (hold SELECT while the 3DS starts)." },
	{ "Expansion Mod", "Newer Pokemon, moves and abilities. Unfinished. By Aqua_, on gamebanana.com (wips/102511). Goes to /luma/titles/" TITLE_ID "." },
	{ "Other mods", "gamebanana.com has more for Ultra Sun and Ultra Moon: looks, music, difficulty. Take one at a time: most replace the same files." },
};
#define HACKS 3
typedef struct { Kind kind; char what; int i; const char *name; } Item;
static Item item[1 + MENUS + GROUPS + MODS + 1 + HACKS];
static int  items, at, top_, plug;
static bool want[MODS], own_hit[MODS];
static OwnPatch own;

static void add(Kind k, char what, int i, const char *name) { item[items++] = (Item){ k, what, i, name }; }
static void compare(uint32_t from, uint32_t to)          // does the user's code.ips change what a mod changes?
{
	for (int m = 0; m < MODS; m++)
		for (int p = 0; p < MOD[m].parts; p++) {
			uint32_t a = MOD[m].part[p].at, b = a + 4 * MOD[m].part[p].n;
			if (a < to && from < b) own_hit[m] = true;
		}
}

static void mods_load(void)
{
	if (!items) {
		add(K_HEAD, 0, 0, "PLUGIN: ONE AT A TIME");
		for (int i = 0; i < MENUS; i++) add(K_ONE, 'p', i, fix_menu[i].name);
		static char head[GROUPS][64];
		for (int g = 0; g < GROUPS; g++) {
			snprintf(head[g], 64, "KVC MOON MODS: %s", GROUP[g].name);
			for (char *c = head[g]; *c; c++) if (*c >= 'a' && *c <= 'z') *c -= 32;
			add(K_HEAD, 0, 0, head[g]);
			for (int m = GROUP[g].first; m < (g + 1 < GROUPS ? GROUP[g + 1].first : MODS); m++) add(K_TICK, 'm', m, MOD[m].name);
		}
		add(K_HEAD, 0, 0, "FULL ROM HACKS: FROM THEIR AUTHORS");
		for (int i = 0; i < HACKS; i++) add(K_INFO, 'h', i, HACK[i].name);
		at = 1;
	}
	plug = fix_menu_installed();
	if (plug < 0) plug = 0;
	for (int m = 0; m < MODS; m++) want[m] = MOD[m].on;
	FILE *f = fopen("sdmc:/3ds/moonfix/mods.txt", "r");
	if (f) {
		char l[64];
		memset(want, 0, sizeof want);
		while (fgets(l, sizeof l, f)) {
			l[strcspn(l, "\r\n")] = 0;
			for (int m = 0; m < MODS; m++) if (!strcmp(l, MOD[m].id)) want[m] = true;
		}
		fclose(f);
	}
	memset(own_hit, 0, sizeof own_hit);
	own = fix_own_patch(compare);
}

static bool mods_save(void)
{
	FILE *f = fopen("sdmc:/3ds/moonfix/mods.new", "w");
	if (!f) return false;
	bool ok = true;
	for (int m = 0; m < MODS; m++) if (want[m] && fprintf(f, "%s\n", MOD[m].id) < 0) ok = false;
	if (fclose(f)) ok = false;
	if (!ok) return false;
	remove("sdmc:/3ds/moonfix/mods.txt");
	return !rename("sdmc:/3ds/moonfix/mods.new", "sdmc:/3ds/moonfix/mods.txt");
}

// The other mod of clash c if m is in it, else -1
static int other(int c, int m) { return CLASH[c].a == m ? CLASH[c].b : CLASH[c].b == m ? CLASH[c].a : -1; }
static bool warned(int m)
{
	if (plug != 0 || !want[m]) return false;
	if (own_hit[m]) return true;
	for (int c = 0; c < CLASHES; c++) { int o = other(c, m); if (o >= 0 && want[o]) return true; }
	return false;
}
static int warnings(void)
{
	int n = 0;
	if (plug != 0) return own != OWN_NONE;
	for (int c = 0; c < CLASHES; c++) n += want[CLASH[c].a] && want[CLASH[c].b];
	for (int m = 0; m < MODS; m++) n += want[m] && own_hit[m];
	return n + (own == OWN_UNREADABLE);
}

// Top screen: what the chosen line does, and in red what gets in its way
static void explain(const char *note)
{
	static char l[6][72];
	char red[400] = "";
	const Item *t = &item[at];
	const char *about = t->what == 'p' ? PLUGIN_ABOUT[t->i] : t->what == 'h' ? HACK[t->i].about : MOD[t->i].help;
	if (note) snprintf(red, sizeof red, "%s", note);
	else if (t->what == 'm') {
		int m = t->i;
		if (own_hit[m]) snprintf(red, sizeof red, "Warning: your own code.ips changes the same place in the game.");
		else if (plug != 0) snprintf(red, sizeof red, "Only works with the plugin KvC Moon Mods.");
		else for (int pass = 0; pass < 2 && !*red; pass++)           // with a ticked mod first, then what could happen
			for (int c = 0; c < CLASHES && !*red; c++) {
				int o = other(c, m);
				if (o < 0 || (!pass && !want[o])) continue;
				if (!pass) snprintf(red, sizeof red, "%s with %s: %s", want[m] ? "Warning" : "Would interfere", MOD[o].name, CLASH[c].why);
			}
	} else if (t->what == 'p' && own == OWN_UNREADABLE)
		snprintf(red, sizeof red, "Warning: you also have a code patch in /luma/titles that cannot be compared. If the game crashes, set it aside.");
	else if (t->what == 'p' && t->i != 0 && own == OWN_READ)
		snprintf(red, sizeof red, "Warning: your own code.ips may change the same places.");
	int r = *red ? ui_wrap(red, l, 4) : 0;
	char keep[4][72];
	memcpy(keep, l, sizeof keep);
	int n = ui_wrap(about, l, 6 - r);
	for (int i = n; i < 6; i++) l[i][0] = 0;
	for (int i = 0; i < r; i++) memcpy(l[6 - r + i], keep[i], 72);
	say(t->name, l[0], l[1], l[2], l[3], l[4], l[5]);
	u.red = r;
}

static void draw_mods(void)
{
	static char st[32];
	UiList l = { .top = top_, .total = items, .chosen = at - top_, .save = "START  Save and activate" };
	int on = 0;
	for (int m = 0; m < MODS; m++) on += want[m];
	if (plug == 0) snprintf(st, sizeof st, "%d on", on); else snprintf(st, sizeof st, "%s", "");
	l.status = st;
	for (; l.rows < LIST_ROWS && top_ + l.rows < items; l.rows++) {
		const Item *t = &item[top_ + l.rows];
		l.row[l.rows] = (UiRow){ t->name, t->kind, t->what == 'p' ? plug == t->i : t->what == 'm' && want[t->i],
		                         t->what == 'm' ? warned(t->i) : t->what == 'p' && plug == t->i && own != OWN_NONE && (t->i || own == OWN_UNREADABLE) };
	}
	ui_draw_top((Surface){ (u16 *)gfxGetFramebuffer(GFX_TOP, GFX_LEFT, NULL, NULL), 400 }, &u);
	ui_draw_list((Surface){ (u16 *)gfxGetFramebuffer(GFX_BOTTOM, GFX_LEFT, NULL, NULL), 320 }, &l);
	gfxFlushBuffers(); gfxSwapBuffers(); gspWaitForVBlank();
}

static void go(int d)
{
	int n = at;
	do n += d > 0 ? 1 : -1; while (n >= 0 && n < items && item[n].kind == K_HEAD);
	if (n < 0) { top_ = 0; return; }
	if (n >= items) return;
	at = n;
	if (at - 1 < top_) top_ = at > 0 && item[at - 1].kind == K_HEAD ? at - 1 : at < top_ ? at : top_;
	if (at >= top_ + LIST_ROWS) top_ = at - LIST_ROWS + 1;
}

static void press(char *note, size_t size)      // A, or a tap, on the chosen line
{
	const Item *t = &item[at];
	*note = 0;
	if (t->what == 'p') plug = t->i;
	if (t->what != 'm') return;
	want[t->i] = !want[t->i];
	if (!want[t->i]) return;
	for (int c = 0; c < CLASHES; c++) {
		int o = other(c, t->i);
		if (o < 0 || !want[o] || !CLASH[c].hard) continue;
		want[o] = false;
		snprintf(note, size, "%s was switched off: both change the same place in the game, only one can work.", MOD[o].name);
	}
}

static bool version_ok(void)
{
	static bool asked;
	int g = game_version();
	logf_("game version %d", g);
	if (g >= 0 && g != GAME_12) {
		say(g ? "Ultra Moon needs update 1.2 first" : "Ultra Moon was not found",
		    g ? "The mods only fit version 1.2. On any other" : "Neither the game nor its update is installed here.",
		    g ? "version they change the wrong places in memory," : "If you use a cartridge, put it in and install the",
		    g ? "and the game crashes. Nothing was installed." : "game's update 1.2, then try again.", NULL,
		    "The title screen must say \"Ver. 1.2\".", NULL);
		return false;
	}
	if (g < 0 && !asked) {
		asked = true;
		say("Please check the game's version", "Moonfix could not read it.", "Start Ultra Moon and look at the title screen.",
		    "It must say \"Ver. 1.2\". On other versions the", "mods make the game crash.", NULL, "It says Ver. 1.2: save once more to install.");
		return false;
	}
	return true;
}

static void install(void)
{
	aptSetHomeAllowed(false);
	u.plugins = u.mods = u.get = NULL;
	u.main = "Installing"; u.progress = 50; draw();
	bool ok = mods_save() && fix_menu_install(plug, "romfs:/menu");
	int l = ok ? loader(1) : loader(-1);
	svcSleepThread(2000000000LL);                // Rosalina saves its setting in the background
	logf_("plugin %d installed %d, loader %d, warnings %d", plug, ok, l, warnings());
	aptSetHomeAllowed(true);
	u.progress = -1;
	u.main = ran ? "A  Restart the 3DS" : "A  Run the fixes";
	show_switches();
	static char on[48];
	int n = 0;
	for (int m = 0; m < MODS; m++) n += want[m];
	snprintf(on, sizeof on, "%d mods start with the game.", n);
	if (ok && l == 1)
		say(plug == 0 ? "KvC Moon Mods are active" : plug == 1 ? "Alolan menu is active" : "Multi-Pokemon menu is active",
		    plug == 0 ? on : "Everything is switched on in the game.",
		    "SELECT in the game opens the menu.", NULL, "Back up your save with Checkpoint first,",
		    "then leave with START and start Ultra Moon.", "Crash? Open Moonfix and press A.");
	else if (ok) say("Installed, but not switched on", "Press L + D-pad down + SELECT and turn on", "\"Plugin Loader\" there.", NULL, "If that line is missing, restart the 3DS first:", "Luma3DS 13.5 is needed.", NULL);
	else say("Could not be installed", "The SD card could not be written, or the copy", "was damaged. Press A to check the card.", NULL, NULL, NULL, NULL);
}

static void mods_page(void)
{
	char note[200] = "";
	bool sure = false, redraw = true;
	mods_load();
	explain(NULL);
	while (aptMainLoop()) {
		if (redraw) { draw_mods(); draw_mods(); redraw = false; }
		gspWaitForVBlank();
		hidScanInput();
		u32 k = hidKeysDown(), rep = hidKeysDownRepeat();
		int tap = -1, was = at;
		if (k & KEY_TOUCH) {
			touchPosition t; hidTouchRead(&t); tap = ui_hit_list(t.px, t.py);
			if (tap >= 0 && top_ + tap < items && item[top_ + tap].kind != K_HEAD) { at = top_ + tap; k |= KEY_A; } 
		}
		if (k & KEY_B || tap == -2) { look(); return; }
		if (k & KEY_START || tap == -3) {
			int w = warnings();
			if (w && !sure) {
				static char l1[72];
				sure = true;
				snprintf(l1, sizeof l1, "%d warning%s: look for the red marks in the list.", w, w == 1 ? "" : "s");
				say("Some mods interfere", l1, "Choose a marked line to read why.", NULL, NULL, "START: save anyway", "B: back without saving");
				u.red = 2;
				redraw = true;
				continue;
			}
			look();
			if (version_ok()) install();
			return;
		}
		*note = 0;
		if (rep & KEY_DOWN) go(1);
		if (rep & KEY_UP) go(-1);
		if (rep & KEY_RIGHT) for (int i = 0; i < LIST_ROWS - 1; i++) go(1);
		if (rep & KEY_LEFT)  for (int i = 0; i < LIST_ROWS - 1; i++) go(-1);
		if (k & KEY_A) press(note, sizeof note);
		if (at != was || k & (KEY_A | KEY_TOUCH) || rep & (KEY_UP | KEY_DOWN)) { sure = false; explain(*note ? note : NULL); redraw = true; }
	}
}

// A new Moonfix brings a new KvC Moon Mods: replace the one on the card, the choice of mods stays.
static bool refresh(void)
{
	if (!fix_menu_outdated()) return false;
	bool ok = fix_menu_install(0, "romfs:/menu");
	logf_("KvC Moon Mods replaced by the version in Moonfix: %d", ok);
	show_switches();
	if (ok) say("KvC Moon Mods were updated", "The new version is already in place, with the", "mods you had chosen.", NULL, "Leave with START and start Ultra Moon.", "L: change the mods", NULL);
	else    say("KvC Moon Mods could not be updated", "The version on the SD card is old. Press L, then", "START, to install it again.", NULL, NULL, NULL, NULL);
	return true;
}

static void back(bool plugins)
{
	int n = plugins ? fix_set_plugins(true) : fix_set_mods(true);
	if (plugins && n > 0) loader(1);
	logf_("%s back: %d", plugins ? "plugins" : "mods", n);
	if (plugins && fix_menu_outdated()) fix_menu_install(0, "romfs:/menu");
	show_switches();
	if (n > 0) say(plugins ? "Plugins are active again" : "Mods are active again", "Leave with START and try Ultra Moon.", NULL,
	               "If it crashes now, this is the cause:", "open Moonfix and press A to set it aside again,",
	               "then get a version made for Ultra Moon", plugins ? "and for your Luma3DS." : "(not Sun, Moon or Ultra Sun).");
	else       say("Nothing was changed", "Another version is already in place, or the", "SD card could not be written.", NULL, NULL, NULL, NULL);
}

// ------------------------------------------------------- HeartGold
static const struct { const char *name, *about; } HG_INFO[] = {
	{ "How to switch in the game", "Hold L + R, then for half a second: Up = no wild Pokemon, Down = walls, Left = shiny, Right = catch, A = one-hit, B = HP, X = EXP, Y = items, SELECT = everything. A rising sound means on, a falling one off." },
	{ "Icon on the HOME Menu", "" },          // text: hg_explain
	{ "Real 3D with the slider", "Exists for HeartGold (DS-Stereo3D by esc-world on github.com), but only for the New 3DS and the Korean game. The screen of older 3DS models is controlled differently. Here, use 3D view above." },
	{ "Sacred Gold", "A changed game: harder, with all 493 Pokemon to catch. By Drayano. You patch your own game with it on a computer. Moonfix checks which of the mods above fit it." },
};
#define HG_INFOS 4
#define HG_PAGE "Mods menu in the game"
#define HG_BOOT "romfs:/menu/nds-bootstrap-nightly.nds"
static bool hpage;                               // wanted: the page in the game's menu
static Item hitem[HG_GROUPS + HG_MODS + 3 + HG_INFOS];
static int  hitems, hat, htop;
static bool hwant[HG_MODS];
#define HG_LIST "sdmc:/3ds/moonfix/heartgold.txt"

static int  hg_other(int c, int m) { return HG_CLASH[c].a == m ? HG_CLASH[c].b : HG_CLASH[c].b == m ? HG_CLASH[c].a : -1; }
static bool hg_warned(int m)
{
	if (!hwant[m]) return false;
	for (int c = 0; c < HG_CLASHES; c++) { int o = hg_other(c, m); if (o >= 0 && hwant[o]) return true; }
	return false;
}
static int hg_warnings(void) { int n = 0; for (int c = 0; c < HG_CLASHES; c++) n += hwant[HG_CLASH[c].a] && hwant[HG_CLASH[c].b]; return n; }

static void hg_load(void)
{
	hitems = 0;
	hitem[hitems++] = (Item){ K_HEAD, 0, 0, "WHILE YOU PLAY" };
	hitem[hitems++] = (Item){ K_TICK, 'p', 0, HG_PAGE };
	for (int g = 0; g < HG_GROUPS; g++) {
		static char head[HG_GROUPS][40];
		snprintf(head[g], 40, "%s", HG_GROUP[g].name);
		for (char *c = head[g]; *c; c++) if (*c >= 'a' && *c <= 'z') *c -= 32;
		hitem[hitems++] = (Item){ K_HEAD, 0, 0, head[g] };
		for (int m = HG_GROUP[g].first; m < (g + 1 < HG_GROUPS ? HG_GROUP[g + 1].first : HG_MODS); m++) hitem[hitems++] = (Item){ hg_fits(m) ? K_TICK : K_INFO, 'm', m, HG_MOD[m].name };
	}
	hitem[hitems++] = (Item){ K_HEAD, 0, 0, "START AND MORE" };
	for (int i = 0; i < HG_INFOS; i++) hitem[hitems++] = (Item){ K_INFO, 'h', i, HG_INFO[i].name };
	hat = 1; htop = 0;
	for (int m = 0; m < HG_MODS; m++) hwant[m] = HG_MOD[m].on;
	hpage = true;
	FILE *f = fopen(HG_LIST, "r");
	if (f) {
		char l[64];
		memset(hwant, 0, sizeof hwant);
		while (fgets(l, sizeof l, f)) {
			l[strcspn(l, "\r\n")] = 0;
			if (!strcmp(l, "no page")) hpage = false;
			for (int m = 0; m < HG_MODS; m++) if (!strcmp(l, HG_MOD[m].id)) hwant[m] = true;
		}
		fclose(f);
	}
	for (int m = 0; m < HG_MODS; m++) if (!hg_fits(m)) hwant[m] = false;
}

static void hg_explain(const char *note)
{
	static char l[6][72];
	char red[300] = "", keep[4][72];
	const Item *t = &hitem[hat];
	const char *about = t->what == 'p' ? "Press L + Down + SELECT in the game, then choose Mods: a list to switch each mod on and off. It comes in a changed nds-bootstrap 2.9.1 that only HeartGold uses. Does the game not start? Untick this and save." : t->what == 'h' ? HG_INFO[t->i].about : HG_MOD[t->i].help;
	if (note) snprintf(red, sizeof red, "%s", note);
	else if (t->what == 'm' && !hg_fits(t->i)) snprintf(red, sizeof red, "Does not fit the game on your SD card, so it stays off.");
	else if (t->what == 'm')
		for (int pass = 0; pass < 2 && !*red; pass++)
			for (int c = 0; c < HG_CLASHES && !*red; c++) {
				int o = hg_other(c, t->i);
				if (o < 0 || (!pass && !hwant[o])) continue;
				snprintf(red, sizeof red, "%s %s: %s", pass ? "Would interfere with" : hwant[t->i] ? "Warning, with" : "Would interfere with", HG_MOD[o].name, HG_CLASH[c].why);
			}
	if (t->what == 'h' && t->i == 1)
		about = hg_icons_there() ? "Your 3DS can do it. Homebrew Launcher: open NDS Forwarder Generator, go to your HeartGold file and press A, then Yes. The icon starts the game with the mods ticked here."
		                         : "Open Universal-Updater, install NDSForwarder and the nds-bootstrap forwarder pack. Then in the Homebrew Launcher open NDS Forwarder Generator, go to your HeartGold file, press A, then Yes. The mods work there too.";
	int r = *red ? ui_wrap(red, l, 3) : 0;
	memcpy(keep, l, sizeof keep);
	int n = ui_wrap(about, l, 6 - r);
	for (int i = n; i < 6; i++) l[i][0] = 0;
	for (int i = 0; i < r; i++) memcpy(l[6 - r + i], keep[i], 72);
	say(t->name, l[0], l[1], l[2], l[3], l[4], l[5]);
	u.red = r;
}

static void hg_draw(void)
{
	static char st[32];
	int on = 0;
	for (int m = 0; m < HG_MODS; m++) on += hwant[m];
	snprintf(st, sizeof st, "%d on", on);
	UiList l = { .top = htop, .total = hitems, .chosen = hat - htop, .save = "START  Save", .title = "HeartGold", .status = st };
	for (; l.rows < LIST_ROWS && htop + l.rows < hitems; l.rows++) {
		const Item *t = &hitem[htop + l.rows];
		l.row[l.rows] = (UiRow){ t->name, t->kind, t->what == 'p' ? hpage : t->what == 'm' && hwant[t->i], t->what == 'm' && hg_warned(t->i) };
	}
	ui_draw_top((Surface){ (u16 *)gfxGetFramebuffer(GFX_TOP, GFX_LEFT, NULL, NULL), 400 }, &u);
	ui_draw_list((Surface){ (u16 *)gfxGetFramebuffer(GFX_BOTTOM, GFX_LEFT, NULL, NULL), 320 }, &l);
	gfxFlushBuffers(); gfxSwapBuffers(); gspWaitForVBlank();
}

static void hg_go(int d)
{
	int n = hat;
	do n += d; while (n >= 0 && n < hitems && hitem[n].kind == K_HEAD);
	if (n < 0) { htop = 0; return; }
	if (n >= hitems) return;
	hat = n;
	if (hat - 1 < htop) htop = hat > 0 && hitem[hat - 1].kind == K_HEAD ? hat - 1 : hat < htop ? hat : htop;
	if (hat >= htop + LIST_ROWS) htop = hat - LIST_ROWS + 1;
}

static void hg_install(void)
{
	FILE *f = fopen("sdmc:/3ds/moonfix/heartgold.new", "w");
	bool ok = f != NULL;
	int n = 0;
	for (int m = 0; f && m < HG_MODS; m++) if (hwant[m]) { n++; if (fprintf(f, "%s\n", HG_MOD[m].id) < 0) ok = false; }
	if (f && !hpage && fprintf(f, "no page\n") < 0) ok = false;
	if (f && fclose(f)) ok = false;
	if (ok) { remove(HG_LIST); ok = !rename("sdmc:/3ds/moonfix/heartgold.new", HG_LIST); }
	aptSetHomeAllowed(false);
	int others = hg_foreign();
	HgResult r = ok ? hg_save(hwant) : HG_WRITE;
	bool page = r != HG_OK || hg_page_on() == hpage || hg_page_set(hpage, HG_BOOT);
	aptSetHomeAllowed(true);
	logf_("heartgold: %d mods, result %d, other cheats on %d, page %d %d, code %lu bytes", n, r, others, hpage, page, (unsigned long)hg_size(&hg_game[0]));
	static char a[72], b[72];
	snprintf(a, sizeof a, "%d mods are on. Leave with B, then START.", n);
	snprintf(b, sizeof b, "Other cheats are also on for this game: %d. If it", others);
	if (r == HG_OK && !page)
		say("Saved, but without the menu", a, "The mods menu could not be written to the SD card.", "It may be full. Switching with buttons works:", "see the end of this list.", NULL, NULL);
	else if (r == HG_OK)
		say("HeartGold is ready", a, hpage ? "In the game: L + Down + SELECT, then Mods." : "Switch in the game with L + R and a button:", hpage ? "Or L + R and a button, see the end of this list." : "see the end of this list.",
		    others ? b : hpage ? "Crash or white screen? Come back here, untick" : "Crash or white screen? Come back here, switch", others ? "crashes, switch those off in the DS menu." : hpage ? "the mods menu and save." : "everything off and save.", NULL); else if (r == HG_DAMAGED)
		say("The cheat file is damaged", "usrcheat.dat could not be read. It was not changed.", "It is in /_nds/TWiLightMenu/extras or /_nds/ntr-forwarder.", "Rename or delete it, then save here again.", NULL, NULL, NULL);
	else say("Could not be saved", "The SD card is full or could not be written.", "Your old cheat file was kept.", NULL, NULL, NULL, NULL);
}

static void hg_wait(const char *head, const char *a, const char *b, const char *c, const char *d)
{
	static const UiList none = { .title = "HeartGold", .status = "", .save = "" };
	say(head, a, b, c, d, NULL, "B: back");
	for (int i = 0; i < 2; i++) {
		ui_draw_top((Surface){ (u16 *)gfxGetFramebuffer(GFX_TOP, GFX_LEFT, NULL, NULL), 400 }, &u);
		ui_draw_list((Surface){ (u16 *)gfxGetFramebuffer(GFX_BOTTOM, GFX_LEFT, NULL, NULL), 320 }, &none);
		gfxFlushBuffers(); gfxSwapBuffers(); gspWaitForVBlank();
	}
}
static void hg_leave(void)                       // until B, START or a tap
{
	while (aptMainLoop()) {
		gspWaitForVBlank(); hidScanInput();
		if (hidKeysDown() & (KEY_B | KEY_START | KEY_TOUCH)) return;
	}
}

static void hg_page(void)
{
	hg_wait("Looking for HeartGold", "The SD card is being searched for the game.", "This can take a moment.", NULL, NULL);
	aptSetHomeAllowed(false);
	hg_find(NULL);
	aptSetHomeAllowed(true);
	bool menu = hg_menu_there();
	logf_("heartgold: TWiLight Menu++ %d, games %d", menu, hg_games);
	for (int g = 0; g < hg_games; g++) {
		logf_("  %s %s crc %08lx readable %d", hg_game[g].path, hg_game[g].code, (unsigned long)hg_game[g].crc, hg_game[g].readable);
		for (int m = 0; m < HG_MODS; m++) if (!hg_game[g].fits[m]) logf_("    does not fit: %s", HG_MOD[m].id);
	}
	if (!menu && !hg_icons_there()) { hg_wait("TWiLight Menu++ was not found", "The HeartGold mods work with TWiLight Menu++ and", "with icons for DS games on the HOME Menu.", "Install it with Universal-Updater, start HeartGold", "in it once, then come back."); hg_leave(); return; }
	if (!hg_games) { hg_wait("HeartGold was not found", "No HeartGold .nds file is on the SD card.", "Zipped games must be unpacked first. A cartridge", "in the slot cannot be changed.", NULL); hg_leave(); return; }
	int fit = 0;
	for (int m = 0; m < HG_MODS; m++) fit += hg_fits(m);
	if (!fit) { hg_wait("This HeartGold cannot be changed", "No mod fits the file on your SD card. It may be", "damaged or strongly modified.", "Details: /3ds/moonfix/log.txt", NULL); hg_leave(); return; }

	char note[160] = "";
	bool sure = false, redraw = true;
	hg_load();
	hg_explain(NULL);
	while (aptMainLoop()) {
		if (redraw) { hg_draw(); hg_draw(); redraw = false; }
		gspWaitForVBlank();
		hidScanInput();
		u32 k = hidKeysDown(), rep = hidKeysDownRepeat();
		int tap = -1, was = hat;
		if (k & KEY_TOUCH) {
			touchPosition t; hidTouchRead(&t); tap = ui_hit_list(t.px, t.py);
			if (tap >= 0 && htop + tap < hitems && hitem[htop + tap].kind != K_HEAD) { hat = htop + tap; k |= KEY_A; }
		}
		if (k & KEY_B || tap == -2) return;
		if (k & KEY_START || tap == -3) {
			int w = hg_warnings();
			if (w && !sure) {
				static char l1[72];
				sure = true;
				snprintf(l1, sizeof l1, "%d warning%s: look for the red marks in the list.", w, w == 1 ? "" : "s");
				say("Some mods interfere", l1, "Choose a marked line to read why.", NULL, NULL, "START: save anyway", "B: back without saving");
				u.red = 2;
			} else { hg_install(); sure = false; }
			redraw = true;
			continue;
		}
		*note = 0;
		if (rep & KEY_DOWN) hg_go(1);
		if (rep & KEY_UP) hg_go(-1);
		if (rep & KEY_RIGHT) for (int i = 0; i < LIST_ROWS - 1; i++) hg_go(1);
		if (rep & KEY_LEFT)  for (int i = 0; i < LIST_ROWS - 1; i++) hg_go(-1);
		if (k & KEY_A && hitem[hat].what == 'p') hpage = !hpage;
		else if (k & KEY_A && hitem[hat].kind == K_TICK) {
			int m = hitem[hat].i;
			hwant[m] = !hwant[m];
			for (int c = 0; hwant[m] && c < HG_CLASHES; c++) {
				int o = hg_other(c, m);
				if (o < 0 || !hwant[o] || !HG_CLASH[c].hard) continue;
				hwant[o] = false;
				snprintf(note, sizeof note, "%s was switched off: only one of the two can work.", HG_MOD[o].name);
			}
		}
		if (hat != was || k & (KEY_A | KEY_TOUCH) || rep & (KEY_UP | KEY_DOWN)) { sure = false; hg_explain(*note ? note : NULL); redraw = true; }
	}
}

// ------------------------------------------------------- the menu of games
static int games_page(int at_)                   // -1 = leave
{
	UiGames g = { { "Ultra Moon", "HeartGold" }, { "Mods, plugins and repair", "Mods and 3D view" }, at_, "Version " VERSION };
	bool redraw = true;
	while (aptMainLoop()) {
		if (redraw) {
			if (!g.chosen) say("Pokemon Ultra Moon", "Choose mods and plugins, or repair the game if it", "crashes.", NULL, "Works with the installed game or the cartridge,", "version 1.2.", NULL);
			else           say("Pokemon HeartGold", "Always shiny, no wild Pokemon, EXP x1000, fast", "level-ups, money, a 3D view and more. Switch them", "on and off while you play.", "From the HOME Menu or in TWiLight Menu++.", NULL, NULL);
			for (int i = 0; i < 2; i++) {
				ui_draw_top((Surface){ (u16 *)gfxGetFramebuffer(GFX_TOP, GFX_LEFT, NULL, NULL), 400 }, &u);
				ui_draw_games((Surface){ (u16 *)gfxGetFramebuffer(GFX_BOTTOM, GFX_LEFT, NULL, NULL), 320 }, &g);
				gfxFlushBuffers(); gfxSwapBuffers(); gspWaitForVBlank();
			}
			redraw = false;
		}
		gspWaitForVBlank();
		hidScanInput();
		u32 k = hidKeysDown();
		if (k & KEY_START) return -1;
		if (k & (KEY_UP | KEY_DOWN)) { g.chosen = !g.chosen; redraw = true; }
		if (k & KEY_TOUCH) { touchPosition t; hidTouchRead(&t); int h = ui_hit_games(t.px, t.py); if (h >= 0) return h; }
		if (k & KEY_A) return g.chosen;
	}
	return -1;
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
	logf_("Ultra Moon version %d (2080 = 1.2)", game_version());
	list("sdmc:/luma/plugins/" TITLE_ID);
	list("sdmc:/luma/titles/" TITLE_ID);
	list("sdmc:/luma/sysmodules");
	look();
	hidSetRepeatParameters(20, 5);
	int game = 0;
	if (!refresh()) {                            // an update of the plugin is shown first
		while ((game = games_page(game > 0)) == 1) hg_page();
		look();
	}
	bool redraw = true;
	if (game >= 0)
	while (aptMainLoop()) {
		if (redraw) { draw(); draw(); redraw = false; }
		gspWaitForVBlank();
		hidScanInput();
		u32 k = hidKeysDown();
		Button b = BTN_NONE;
		if (k & KEY_TOUCH) { touchPosition t; hidTouchRead(&t); b = ui_hit(t.px, t.py); }
		if (k & KEY_START) break;
		if (k & KEY_B) {
			game = 0;
			while ((game = games_page(game > 0)) == 1) hg_page();
			if (game < 0) break;
			look();
			redraw = true;
			continue;
		}
		if (k & KEY_A || b == BTN_MAIN) { if (ran) restart(); else run(); redraw = true; }
		else if ((k & KEY_L || b == BTN_GET) && u.get)         { mods_page(); redraw = true; }
		else if ((k & KEY_X || b == BTN_PLUGINS) && u.plugins) { back(true); redraw = true; }
		else if ((k & KEY_Y || b == BTN_MODS) && u.mods)       { back(false); redraw = true; }
	}
	romfsExit();
	gfxExit();
	return 0;
}
