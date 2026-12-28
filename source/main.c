// KvC Mooncast, the app: installs and switches the background module, shows the code
// and the address. The streaming itself is in sysmod/.
#include <3ds.h>
#include <arpa/inet.h>
#include <malloc.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <unistd.h>
#include "bg_bin.h"
#include "config.h"
#include "service.h"
#include "ui.h"

static UiState ui = { .light = true, .version = MC_VERSION };
static bool turned_on = true;                 // the user's wish, kept for the next start

static void save(void)
{
	FILE *f = fopen(CAST_CONFIG, "w");
	if (!f) { ui.message = "Could not write to the SD card."; return; }
	fprintf(f, "%d %d %d\n", ui.code, ui.light, turned_on);
	fclose(f);
}

static void load(void)
{
	Settings s;
	int on = 1, a, b;
	mkdir("sdmc:/3ds", 0777);
	mkdir(CAST_DIR, 0777);
	if (!settings_load(&s)) return;
	ui.code = s.code; ui.light = s.light != 0;
	FILE *f = fopen(CAST_CONFIG, "r");
	if (f) { if (fscanf(f, "%d %d %d", &a, &b, &on) == 3) turned_on = on != 0; fclose(f); }
}

static void new_code(void)
{
	u32 r = (u32)svcGetSystemTick();
	bool ps = R_SUCCEEDED(psInit());
	if (ps) { PS_GenerateRandomBytes(&r, sizeof r); psExit(); }
	ui.code = 1000 + (int)(r % 9000);
	save();
}

static Surface screen(gfxScreen_t s) { return (Surface){ (u16 *)gfxGetFramebuffer(s, GFX_LEFT, NULL, NULL), s == GFX_TOP ? 400 : 320 }; }
static void draw(gfxScreen_t s)
{
	if (s == GFX_TOP) ui_draw_top(screen(s), &ui); else ui_draw_bottom(screen(s), &ui);
	Surface f = screen(s);
	GSPGPU_FlushDataCache(f.px, (u32)f.w * 480);
	gfxScreenSwapBuffers(s, false);
	gspWaitForVBlank();
}

static void refresh(void)                      // when something looks different, and every few seconds: the HOME Menu may have been open
{
	static int calm;
	static UiState was;
	static char ip[20];
	char now[20] = "";
	if (ui.ip) snprintf(now, sizeof now, "%s", ui.ip);
	const bool same_ip = !strcmp(now, ip);
	was.ip = ui.ip;
	if (same_ip && !memcmp(&was, &ui, sizeof ui) && ++calm < 10) return;
	calm = 0;
	was = ui;
	memcpy(ip, now, sizeof ip);
	draw(GFX_BOTTOM);
	draw(GFX_TOP);
}

static void toggle(bool on)
{
	ui.busy = true;
	draw(GFX_BOTTOM);
	ui.message = NULL;
	if (on) ui.message = service_start();
	else if (!service_stop()) ui.message = "It did not stop. Restart the 3DS.";
	ui.busy = false;
	ui.on = service_running();
}

// This console's address, whether streaming is switched on or not.
static void address(void)
{
	static char ip[20];
	static u32 *mem;
	static bool up;
	if (!mem) mem = memalign(0x1000, 0x40000);
	if (!up && mem) up = R_SUCCEEDED(socInit(mem, 0x40000));
	u32 a = up ? (u32)gethostid() : 0, wifi = 0;
#ifdef CAST_APP_TEST
	if (!a) a = htonl(0xC0A8B27B);                            // 192.168.178.123, to see that it fits
#endif
	if (a == htonl(INADDR_LOOPBACK)) a = 0;
	if (a == 0xFFFFFFFFu) a = 0;
	FILE *f = !a && ui.on ? fopen(CAST_STATUS, "r") : NULL;      // the module may know it already
	if (f) { int s; unsigned long m; if (fscanf(f, "%d %lu", &s, &m) == 2) a = (u32)m; fclose(f); }
	if (a) snprintf(ip, sizeof ip, "%lu.%lu.%lu.%lu", (unsigned long)(a & 255), (unsigned long)(a >> 8 & 255), (unsigned long)(a >> 16 & 255), (unsigned long)(a >> 24));
	ui.ip = a ? ip : NULL;
	ui.connecting = !a && R_SUCCEEDED(ACU_GetWifiStatus(&wifi)) && wifi;
}

static void live(void)
{
	int state = 0;
	FILE *f = ui.on ? fopen(CAST_STATUS, "r") : NULL;    // written by the module
	if (f) { if (fscanf(f, "%d", &state) != 1) state = 0; fclose(f); }
	ui.watched = state == 2;
}

static void restart(void)
{
	ui.restarting = true;
	draw(GFX_BOTTOM);
	svcSleepThread(1500000000);
#ifndef CAST_APP_TEST
	if (R_SUCCEEDED(ptmSysmInit())) { PTMSYSM_RebootAsync(0); ptmSysmExit(); svcSleepThread(3000000000LL); }
	APT_HardwareResetAsync();
	svcSleepThread(3000000000LL);
#endif
}

int main(void)
{
	gfxInit(GSP_RGB565_OES, GSP_RGB565_OES, false);
	romfsInit();
	acInit();
	ui_set_backdrop((const u16 *)bg_bin);
	load();
	if (!ui.code) new_code();
	ui.on = service_running();
	ui.setup = luma_needs_option();
	live();
	address();
	draw(GFX_TOP);
	if (turned_on && !ui.setup) toggle(true);         // also brings a newer version of the module in place
	u64 next = 0;
	while (aptMainLoop()) {
		hidScanInput();
		u32 k = hidKeysDown();
		Button b = BTN_NONE;
		if (k & KEY_TOUCH) { touchPosition t; hidTouchRead(&t); b = ui_hit(t.px, t.py); }
		if (k & KEY_START) break;
		if (ui.setup && (k & KEY_A || b == BTN_SWITCH)) {
			ui.busy = true;
			draw(GFX_BOTTOM);
			ui.message = luma_switch_on();
			ui.busy = false;
			if (!ui.message) { turned_on = true; save(); restart(); }
		} else if (k & KEY_A || b == BTN_SWITCH) { turned_on = !ui.on; toggle(turned_on); save(); }
		if (k & KEY_X || b == BTN_LIGHT) { ui.light = !ui.light; save(); }
		if (k & KEY_Y || b == BTN_NEW) new_code();
		if (k) { next = 0; draw(GFX_BOTTOM); }
		if (osGetTime() >= next) { next = osGetTime() + (ui.on ? 200 : 500); ui.on = service_running(); live(); address(); refresh(); }
		else gspWaitForVBlank();
	}
	socExit();
	acExit();
	romfsExit();
	gfxExit();
	return 0;
}
