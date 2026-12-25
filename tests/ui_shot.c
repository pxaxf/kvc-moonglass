// Draws the interface on a PC and writes .ppm pictures.
#include <stdio.h>
#include <stdlib.h>
#include "../source/ui.h"
static void ppm(const char *n, Surface s)
{
	FILE *f = fopen(n, "wb"); fprintf(f, "P6 %d 240 255\n", s.w);
	for (int y = 0; y < 240; y++) for (int x = 0; x < s.w; x++) {
		uint16_t c = s.px[x * 240 + 239 - y];
		fputc((c >> 11) * 255 / 31, f); fputc((c >> 5 & 63) * 255 / 63, f); fputc((c & 31) * 255 / 31, f);
	}
	fclose(f);
}
int main(void)
{
	Surface b = { calloc(320 * 240, 2), 320 }, t = { calloc(400 * 240, 2), 400 };
	FILE *g = fopen("../data/bg.bin", "rb"); static uint16_t bg[320 * 240];
	if (!g || !fread(bg, 2, 320 * 240, g)) return 1;
	fclose(g); ui_set_backdrop(bg);
	UiState u = { .version = "Version 1.2.0", .progress = -1, .main = "A  Run the fixes", .get = "L  Install shiny, crit, hatch and money mods", .plugins = "X  Plugins back", .mods = "Y  Mods back",
		.row = { { "Luma3DS", "13.3.1, update to 13.5", M_TODO }, { "Plugin Loader", "on", M_TODO }, { "Ultra Moon plugins", "none found", M_IDLE },
		         { "Ultra Moon mods", "set aside", M_GOOD }, { "SD card", "READ ERRORS", M_BAD } },
		.head = "Ultra Moon repair", .line = { "Press A. Nothing is deleted:", "- the Plugin Loader is switched off", "- Ultra Moon's plugins and mods are set aside",
		"- Luma3DS is updated if it is old (backup kept)", "- 32 MB are written to the SD card and checked", "Your save is not touched.  START: exit" } };
	ui_draw_bottom(b, &u); ppm("bottom.ppm", b); ui_draw_top(t, &u); ppm("top.ppm", t);
	u.progress = 60; u.main = "Checking the SD card"; ui_draw_bottom(b, &u); ppm("busy.ppm", b);
	return 0;
}
