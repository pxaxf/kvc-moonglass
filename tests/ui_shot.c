// Draws the interface on a PC and writes .ppm pictures.
#include <stdio.h>
#include <stdlib.h>
#include "../source/ui.h"
static void ppm(const char *n, Surface s)        // the way the person sees it
{
	const int w = s.turned ? 240 : s.w, h = s.turned ? s.w : 240;
	FILE *f = fopen(n, "wb"); fprintf(f, "P6 %d %d 255\n", w, h);
	for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
		uint16_t c = s.turned == 1 ? s.px[(s.w - 1 - y) * 240 + 239 - x] : s.turned == 2 ? s.px[y * 240 + x] : s.px[x * 240 + 239 - y];
		fputc((c >> 11) * 255 / 31, f); fputc((c >> 5 & 63) * 255 / 63, f); fputc((c & 31) * 255 / 31, f);
	}
	fclose(f);
}
int main(int argc, char **argv)
{
	Surface b = { calloc(320 * 240, 2), 320, 0 }, t = { calloc(400 * 240, 2), 400, 0 };
	FILE *g = fopen(BG, "rb"); static uint16_t bg[320 * 240];
	if (!g || !fread(bg, 2, 320 * 240, g)) return 1;
	fclose(g); ui_set_backdrop(bg); ui_press(-1, -1);
	for (b.turned = 0; b.turned < 3; b.turned++) {
		char n[32];
#define SHOT(name) do { snprintf(n, sizeof n, name "%d.ppm", b.turned); ppm(n, b); } while (0)
		UiState u = { .version = "2.9.0", .want_jack = true, .jack_on = true, .mic_ok = true, .gain = 24, .peak = 9000, .hold = 14000,
		              .minutes_left = 212, .mode = b.turned ? "368x640" : "480x240", .fps = 20, .shape = b.turned ? b.turned + 1 : 0 };
		ui_draw_bottom(b, &u); SHOT("ready");
		u.recording = true; u.seconds = 754; u.peak = 30000; u.hold = 32700; u.clip = true; u.dropped_pct = 13;
		ui_draw_bottom(b, &u); SHOT("recording");
		u = (UiState){ .version = "2.9.0", .want_jack = true, .jack_on = true, .jack_half = true, .message = "Talk and pull the plug slowly out, about 3 mm.", .message_is_error = true, .mic_ok = true, .gain = 60, .peak = 900, .hold = 2000, .autogain = true, .front_camera = true,
		               .minutes_left = 9, .mode = "272x480", .fps = 30, .shape = b.turned ? b.turned + 1 : 1 };
		ui_draw_bottom(b, &u); SHOT("hint");
		PhotoView p = { .camera = "Selfie", .shape = b.turned ? "9:16" : "4:3", .shape_label = b.turned ? "Turned" : "Shape", .timer = "10 s", .size = "640x480", .shape_kind = b.turned ? b.turned + 1 : 0, .changed = 2 };
		ui_draw_photo(b, &p); SHOT("photo");
		static const char *const l[12] = { "Scene", "Brightness", "Contrast", "Sharpness", "White balance", "Filter", "Low light", "Less noise", "Corners", "Quality", "All normal", "Done" };
		static const char *const w[12] = { "Landscape", "+3", "0", "0", "Light bulb", "Black/white", "Off", "On", "Normal", "Best", NULL, NULL };
		for (int i = 0; i < 12; i++) p.tile[i] = (PhotoTile){ l[i], w[i], i == 1 };
		p.settings = true; p.sel = 4;
		ui_draw_photo(b, &p); SHOT("settings");
	}
	b.turned = 0;
	UiState u = { .outside_page = true, .source = "Both screens", .hotkey = "L + SELECT" };
	ui_draw_bottom(b, &u); ppm("outside.ppm", b);
	u.outside_on = true; u.source = "Selfie camera"; ui_draw_bottom(b, &u); ppm("outside_on.ppm", b);
	GalleryView v = { .sel = 1, .tab = 1, .page = 2, .pages = 5 };
	for (int i = 0; i < 6; i++) v.tile[i] = (Tile){ true, i % 3, i == 2 ? "A long name of a song.mp3" : "31.12.  23:24", NULL };
	ui_draw_gallery(b, &v); ppm("gallery.ppm", b);
	PlayerView q = { .name = "2027-01-01_12-34-56.avi", .info = "1 Jan 2027, 12:34    270x480", .moving = true, .playing = true, .tall = true, .message = "Unplug the mic to hear sound", .pos = 12, .len = 75 };
	ui_draw_player(b, &q); ppm("player.ppm", b);
	if (argc > 3) {
		int w = atoi(argv[2]), h = atoi(argv[3]); uint8_t *y = malloc(w * h * 2);
		FILE *f = fopen(argv[1], "rb"); if (!f || !fread(y, 1, w * h * 2, f)) return 1;
		fclose(f); u = (UiState){ .recording = true, .seconds = 12, .dropped_pct = 12 };
		ui_draw_frame(t, y, w, h, (Part){ 0, 0, w, h }, argc > 4); ui_draw_overlay(t, &u); ppm("top0.ppm", t);
		ui_draw_frame(t, y, w, h, (Part){ 184, 0, 270, 480 }, argc > 4); u.recording = false; u.minutes_left = 88; ui_draw_overlay(t, &u); ppm("top1.ppm", t);
		t.turned = 1;
		ui_draw_frame(t, y, w, h, (Part){ 0, 60, 640, 360 }, argc > 4); u.recording = true; ui_draw_overlay(t, &u); ppm("top2.ppm", t);
	}
	return 0;
}
