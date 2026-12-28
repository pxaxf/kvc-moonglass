// KvC Mooncast, the app: installs and switches the background module, shows the code
// and the address. The streaming itself is in sysmod/.
#include <3ds.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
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

// What the module last wrote: its state and this console's address.
static void live(void)
{
	static char ip[20];
	int state = 0; unsigned long a = 0;
	FILE *f = ui.on ? fopen(CAST_STATUS, "r") : NULL;
	if (f) { if (fscanf(f, "%d %lu", &state, &a) != 2) state = 0, a = 0; fclose(f); }
	ui.watched = state == 2;
	ui.ip = NULL;
	if (a) { snprintf(ip, sizeof ip, "%lu.%lu.%lu.%lu", a & 255, a >> 8 & 255, a >> 16 & 255, a >> 24); ui.ip = ip; }
	else if (!ui.on) {
		u32 w = 0;
		if (R_SUCCEEDED(ACU_GetWifiStatus(&w)) && w) ui.ip = "Turn on first";
	}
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
	draw(GFX_TOP);
	if (turned_on) toggle(true);                      // also brings a newer version of the module in place
	u64 next = 0;
	while (aptMainLoop()) {
		hidScanInput();
		u32 k = hidKeysDown();
		Button b = BTN_NONE;
		if (k & KEY_TOUCH) { touchPosition t; hidTouchRead(&t); b = ui_hit(t.px, t.py); }
		if (k & KEY_START) break;
		if (k & KEY_A || b == BTN_SWITCH) { turned_on = !ui.on; toggle(turned_on); save(); }
		if (k & KEY_X || b == BTN_LIGHT) { ui.light = !ui.light; save(); }
		if (k & KEY_Y || b == BTN_NEW) new_code();
		if (k) next = 0;
		if (osGetTime() >= next) { next = osGetTime() + 500; ui.on = service_running(); live(); draw(GFX_BOTTOM); }
		else gspWaitForVBlank();
	}
	acExit();
	romfsExit();
	gfxExit();
	return 0;
}
