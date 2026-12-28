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
int main(int argc, char **argv)
{
	Surface b = { calloc(320 * 240, 2), 320 }, t = { calloc(400 * 240, 2), 400 };
	FILE *g = fopen(BG, "rb"); static uint16_t bg[320 * 240];
	if (!g || !fread(bg, 2, 320 * 240, g)) return 1;
	fclose(g); ui_set_backdrop(bg);
	UiState u = { .version = "Version 2.7.0", .want_jack = true, .jack_on = true, .mic_ok = true, .gain = 24, .peak = 9000, .hold = 14000,
	              .minutes_left = 212, .mode = "480x240", .fps = 20 };
	ui_draw_bottom(b, &u); ppm("ready.ppm", b);
	u.recording = true; u.seconds = 754; u.peak = 30000; u.hold = 32700; u.clip = true; u.dropped_pct = 3;
	ui_draw_bottom(b, &u); ppm("recording.ppm", b);
	u = (UiState){ .version = "Version 2.7.0", .want_jack = true, .jack_on = true, .jack_half = true, .message = "Talk and pull the plug slowly out, about 3 mm.", .message_is_error = true, .mic_ok = true, .gain = 60, .peak = 900, .hold = 2000, .autogain = true, .front_camera = true,
	               .minutes_left = 9, .mode = "400x240", .fps = 30 };
	ui_draw_bottom(b, &u); ppm("nojack.ppm", b);
	u = (UiState){ .outside_page = true, .source = "Both screens", .hotkey = "L + SELECT" };
	ui_draw_bottom(b, &u); ppm("outside.ppm", b);
	u.outside_on = true; u.source = "Selfie camera"; ui_draw_bottom(b, &u); ppm("outside_on.ppm", b);
	if (argc > 3) {
		int w = atoi(argv[2]), h = atoi(argv[3]); uint8_t *y = malloc(w * h * 2);
		FILE *f = fopen(argv[1], "rb"); if (!f || !fread(y, 1, w * h * 2, f)) return 1;
		fclose(f); u.recording = true; u.seconds = 12;
		ui_draw_frame(t, y, w, h, argc > 4); ui_draw_overlay(t, &u); ppm("top.ppm", t);
	}
	return 0;
}
