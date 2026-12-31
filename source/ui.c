#include "ui.h"
#include "qrcodegen.h"
#include "font_data.h"
#include "level.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

#define RGB(r, g, b) (uint16_t)(((r) >> 3) << 11 | ((g) >> 2) << 5 | ((b) >> 3))
#define C_TEXT   RGB( 24,  50,  78)
#define C_DIM    RGB( 58,  92, 124)
#define C_WHITE  RGB(255, 255, 255)
#define C_ICE    RGB( 96, 172, 226)
#define C_DEEP   RGB( 44, 116, 180)
#define C_RED    RGB(212,  42,  58)
#define C_WINE   RGB(120,  14,  30)
#define C_SHADE  RGB( 60, 106, 146)
#define C_BLACK  0

typedef struct { int x, y, w, h; } Rect;
static const Rect R_STATUS  = {  10,  28, 300, 52 };
static const Rect R_DOWN    = {  10,  86,  40, 34 };
static const Rect R_UP      = { 110,  86,  40, 34 };
static const Rect R_AUTO    = { 158,  86, 152, 34 };
static const Rect R_REC     = {  10, 126, 140, 54 };
static const Rect R_CAM     = { 158, 126,  72, 54 };
static const Rect R_MODE    = { 238, 126,  72, 54 };
static const Rect R_OUTSIDE = {  10, 186, 138, 28 };
static const Rect R_PHOTO   = { 155, 186,  74, 28 };
static const Rect R_GALLERY = { 236, 186,  74, 28 };
static const Rect R_HEAD    = { 220,   2,  90, 24 };
static const Rect R_SWITCH  = {  10,  28, 300, 54 };
static const Rect R_SOURCE  = {  10,  88, 176, 54 };
static const Rect R_HOTKEY  = { 194,  88, 116, 54 };

static const uint16_t *backdrop;
void ui_set_backdrop(const uint16_t *px) { backdrop = px; }

static inline uint16_t *at(Surface s, int x, int y) { return s.px + x * 240 + (239 - y); }

static void fill(Surface s, int x, int y, int w, int h, uint16_t c)
{
	if (x < 0) { w += x; x = 0; }
	if (y < 0) { h += y; y = 0; }
	if (x + w > s.w) w = s.w - x;
	if (y + h > 240) h = 240 - y;
	if (h <= 0) return;
	for (int i = 0; i < w; i++) {
		uint16_t *p = at(s, x + i, y + h - 1);
		for (int j = 0; j < h; j++) p[j] = c;
	}
}

void ui_clear(Surface s, uint16_t c) { fill(s, 0, 0, s.w, 240, c); }

static inline uint16_t mix(uint16_t bg, uint16_t fg, int a)  // a: 0..32
{
	uint32_t b = (bg | (uint32_t)bg << 16) & 0x07E0F81F, f = (fg | (uint32_t)fg << 16) & 0x07E0F81F;
	b = (b + (((f - b) * (uint32_t)a) >> 5)) & 0x07E0F81F;
	return (uint16_t)(b | b >> 16);
}

static inline void blend(Surface s, int x, int y, uint16_t c, int a)
{
	if (a <= 0 || x < 0 || y < 0 || x >= s.w || y >= 240) return;
	uint16_t *p = at(s, x, y);
	*p = mix(*p, c, a > 32 ? 32 : a);
}

// How far the rounded corner cuts into column `i` of a pane, in 1/16 pixel.
static int corner(int i, int w, int r)
{
	float d = i < r ? r - i - .5f : i >= w - r ? i - (w - r) + .5f : 0;
	return d <= 0 ? 0 : (int)((r - sqrtf(r * r - d * d)) * 16);
}

// A pane of glass: tint over whatever is behind it, brighter towards the top,
// a white upper rim and a soft shadow below.
static void glass(Surface s, Rect r, int rad, uint16_t tint, int top, int bottom)
{
	if (rad > r.h / 2) rad = r.h / 2;
	for (int i = 0; i < r.w; i++) {
		int c = corner(i, r.w, rad), full = c >> 4, part = 16 - (c & 15);
		int x = r.x + i, y0 = r.y + full, y1 = r.y + r.h - 1 - full;
		blend(s, x, y1 + 1, C_SHADE, 9);
		blend(s, x, y1 + 2, C_SHADE, 4);
		for (int y = y0; y <= y1; y++) {
			int a = top + (bottom - top) * (y - r.y) / r.h;
			if (y == y0 || y == y1) a = a * part / 16;
			blend(s, x, y, tint, a);
		}
		blend(s, x, y0, C_WHITE, 24 * part / 16);
		if (part < 16) blend(s, x, y0 + 1, C_WHITE, 24 * (16 - part) / 16);
		blend(s, x, y1, C_WHITE, 9);
	}
	for (int y = r.y + rad; y < r.y + r.h - rad; y++) { blend(s, r.x, y, C_WHITE, 15); blend(s, r.x + r.w - 1, y, C_WHITE, 9); }
}
#define PANE(r)   glass(s, r, 10, C_WHITE, 17, 9)

static void disc(Surface s, float cx, float cy, float r, uint16_t c)
{
	for (int y = (int)(cy - r - 1); y <= (int)(cy + r + 1); y++)
		for (int x = (int)(cx - r - 1); x <= (int)(cx + r + 1); x++) {
			float d = r + .5f - sqrtf((x - cx) * (x - cx) + (y - cy) * (y - cy));
			if (d > 0) blend(s, x, y, c, d >= 1 ? 32 : (int)(d * 32));
		}
}

// The logo: a crescent with bars of sound in it.
static void logo(Surface s, float cx, float cy, float r, uint16_t c)
{
	for (int y = (int)(cy - r - 1); y <= (int)(cy + r + 1); y++)
		for (int x = (int)(cx - r - 1); x <= (int)(cx + r + 1); x++) {
			float ex = x - cx - r * .40f, ey = y - cy + r * .16f;
			float d = r + .5f - sqrtf((x - cx) * (x - cx) + (y - cy) * (y - cy));
			float e = sqrtf(ex * ex + ey * ey) - r * .84f + .5f;
			d = d > 1 ? 1 : d;
			e = e > 1 ? 1 : e;
			if (d > 0 && e > 0) blend(s, x, y, c, (int)(d * e * 32));
		}
	static const uint8_t h[3] = { 30, 62, 38 };
	for (int i = 0; i < 3; i++) {
		int n = (int)(r * h[i] / 100);
		fill(s, (int)(cx + r * (.08f + i * .32f)), (int)(cy - r * .12f) - n, r > 12 ? 3 : 1, 2 * n + 1, c);
	}
}

// A plain ring with a filled middle: record, or the switch of the outside page.
static void knob(Surface s, float x, float y, float r, bool lit)
{
	disc(s, x, y, r, C_DEEP);
	disc(s, x, y, r - 2.5f, C_WHITE);
	disc(s, x, y, r - 5.5f, lit ? C_DEEP : RGB(176, 200, 220));
}

static int text_w(const Font *f, const char *t)
{
	int w = 0;
	for (; *t; t++) if (*t >= f->lo && *t <= f->hi) w += f->gl[*t - f->lo].w;
	return w;
}

static int text(Surface s, const Font *f, int x, int y, const char *t, uint16_t c)
{
	for (; *t; t++) {
		if (*t < f->lo || *t > f->hi) continue;
		const Glyph *g = &f->gl[*t - f->lo];
		int i = 0;
		for (int gy = 0; gy < f->h; gy++)
			for (int gx = 0; gx < g->w; gx++, i++) {
				int a = f->px[g->off + (i >> 1)] >> ((i & 1) * 4) & 15;
				if (a) blend(s, x + gx, y + gy, c, a * 2 + (a >> 2));
			}
		x += g->w;
	}
	return x;
}

static void centred(Surface s, const Font *f, Rect r, const char *t, uint16_t c)
{
	text(s, f, r.x + (r.w - text_w(f, t)) / 2, r.y + (r.h - f->h) / 2, t, c);
}
static void right(Surface s, const Font *f, int x, int y, const char *t, uint16_t c) { text(s, f, x - text_w(f, t), y, t, c); }

static void two_lines(Surface s, Rect r, const char *small, const char *big, uint16_t c)
{
	Rect a = { r.x, r.y + r.h / 2 - 23, r.w, 18 }, b = { r.x, r.y + r.h / 2 - 3, r.w, 24 };
	PANE(r);
	centred(s, &font_small, a, small, C_DIM);
	centred(s, &font_mid, b, big, c);
}

static void footer(Surface s, const UiState *u, const char *left, const char *r)
{
	if (u->message) { text(s, &font_small, 14, 219, u->message, u->message_is_error ? C_WINE : C_TEXT); return; }
	text(s, &font_small, 14, 219, left, C_TEXT);
	right(s, &font_small, 306, 219, r, C_TEXT);
}

static void title(Surface s, const char *t, const char *r)
{
	logo(s, 20, 14, 9, C_DEEP);
	text(s, &font_mid, 36, 14 - font_mid.h / 2, t, C_TEXT);
	right(s, &font_small, 306, 14 - font_small.h / 2, r, C_TEXT);
}

// The meter shows where the voice should be instead of decibels.
static void meter(Surface s, const UiState *u)
{
	const Rect m = { 20, 53, 280, 10 };                         // -54 .. 0 dBFS
	const int from = m.w * 36 / 54, to = m.w * 50 / 54;         // good: -18 .. -4
	fill(s, m.x, m.y, m.w, m.h, RGB(176, 200, 220));
	fill(s, m.x + from, m.y, to - from, m.h, RGB(142, 186, 222));
	int bar = level_bar(u->peak, m.w), hold = level_bar(u->hold, m.w);
	fill(s, m.x, m.y, bar < to ? bar : to, m.h, C_DEEP);
	if (bar > to) fill(s, m.x + to, m.y, bar - to, m.h, C_RED);
	if (hold > 4) fill(s, m.x + hold - 2, m.y - 1, 2, m.h + 2, C_TEXT);
	text(s, &font_small, m.x, 62, "Quiet", C_DIM);
	text(s, &font_small, m.x + (from + to - text_w(&font_small, "Good")) / 2, 62, "Good", C_TEXT);
	right(s, &font_small, m.x + m.w, 62, "Loud", u->clip ? C_RED : C_DIM);
}

static void main_page(Surface s, const UiState *u)
{
	char t[56];
	title(s, "KvC Moonglass", u->version);

	PANE(R_STATUS);
	const char *st = !u->mic_ok ? "No microphone"
	               : u->jack_failed ? "Jack mic could not be set"
	               : u->jack_on || u->want_jack ? (u->jack_half ? "Mic: jack, half plugged" : "Mic: audio jack") : "Mic: 3DS";
	text(s, &font_mid, 20, 30, st, u->mic_ok && !u->jack_failed ? C_TEXT : C_WINE);
	right(s, &font_small, 300, 33, "B  Change", C_DIM);
	meter(s, u);

	PANE(R_DOWN); centred(s, &font_mid, R_DOWN, "-", C_TEXT);
	PANE(R_UP);   centred(s, &font_mid, R_UP,   "+", C_TEXT);
	const Rect gl = { 50, 85, 60, 16 }, gv = { 50, 100, 60, 20 };
	centred(s, &font_small, gl, "Mic level", C_TEXT);
	snprintf(t, sizeof t, "%d", u->gain);
	centred(s, &font_mid, gv, t, C_TEXT);
	if (u->autogain) glass(s, R_AUTO, 10, C_ICE, 30, 24); else PANE(R_AUTO);
	centred(s, &font_mid, R_AUTO, u->autogain ? "Keep talking..." : "Y  Set it for me", C_TEXT);

	if (u->recording) {
		glass(s, R_REC, 14, C_RED, 28, 31);
		snprintf(t, sizeof t, "%02d:%02d", u->seconds / 60, u->seconds % 60);
		centred(s, &font_big, R_REC, t, C_WHITE);
	} else {
		glass(s, R_REC, 14, C_WHITE, 24, 15);
		knob(s, R_REC.x + 27, R_REC.y + 27, 14, !u->saving);
		text(s, &font_mid, R_REC.x + 52, R_REC.y + 27 - font_mid.h / 2, u->saving ? "Saving..." : "A  Record", C_TEXT);
	}
	uint16_t c = u->recording || u->saving ? C_DIM : C_TEXT;
	two_lines(s, R_CAM, "X  Camera", u->front_camera ? "Selfie" : "Back", c);
	snprintf(t, sizeof t, "R  %d fps", u->fps);
	two_lines(s, R_MODE, t, u->mode, c);

	PANE(R_OUTSIDE);
	text(s, &font_small, 18, 200 - font_small.h / 2, "SELECT  Outside", c);
	right(s, &font_small, 141, 200 - font_small.h / 2, u->outside_on ? "On" : "Off", u->outside_on ? C_DEEP : C_DIM);
	PANE(R_PHOTO);
	int px = R_PHOTO.x + 12;                                    // a small arrow: D-pad left
	for (int i = 0; i < 6; i++) fill(s, px + i, 200 - i, 1, 2 * i + 1, c);
	text(s, &font_small, px + 14, 200 - font_small.h / 2, "Photo", c);
	PANE(R_GALLERY);
	centred(s, &font_small, R_GALLERY, "L  Gallery", c);

	if (u->recording) snprintf(t, sizeof t, "A  Stop");
	else if (u->minutes_left >= 0) snprintf(t, sizeof t, "Space for about %d min", u->minutes_left);
	else snprintf(t, sizeof t, "Checking SD card");
	char r[40] = "START  Exit";
	if (u->recording) snprintf(r, sizeof r, "%d%% repeated pictures", u->dropped_pct);
	footer(s, u, t, r);
}

static void outside_page(Surface s, const UiState *u)
{
	title(s, "Record outside the app", "B  Back");

	if (u->outside_on) glass(s, R_SWITCH, 14, C_ICE, 30, 22); else glass(s, R_SWITCH, 14, C_WHITE, 24, 15);
	knob(s, R_SWITCH.x + 27, R_SWITCH.y + 27, 14, u->outside_on);
	text(s, &font_mid, 62, 33, u->outside_busy ? "One moment..." : u->outside_on ? "A  Turn off" : "A  Turn on", C_TEXT);
	text(s, &font_small, 62, 55, u->outside_on ? "Ready in games and the HOME Menu" : "Stays on until the console is turned off", C_TEXT);

	two_lines(s, R_SOURCE, "X  What to record", u->source, C_TEXT);
	two_lines(s, R_HOTKEY, "Y  Start and stop", u->hotkey, C_TEXT);
	text(s, &font_small, 14, 150, "Press both buttons in any game to start or stop.", C_TEXT);
	text(s, &font_small, 14, 168, "The light next to the screen: red while recording,", C_TEXT);
	text(s, &font_small, 14, 186, "green when saved, three red blinks if it did not work.", C_TEXT);
	footer(s, u, "Shows up in the 3DS Camera (one screen)", "");
}

void ui_draw_bottom(Surface s, const UiState *u)
{
	if (backdrop) memcpy(s.px, backdrop, 320 * 240 * 2); else ui_clear(s, RGB(190, 216, 236));
	if (u->outside_page) outside_page(s, u); else main_page(s, u);
}

void ui_draw_overlay(Surface s, const UiState *u)
{
	if (!u->recording) return;
	char t[24];
	snprintf(t, sizeof t, "%02d:%02d", u->seconds / 60, u->seconds % 60);
	Rect r = { 8, 8, text_w(&font_mid, t) + 38, 26 };
	glass(s, r, 13, C_WHITE, 24, 18);
	disc(s, 22, 21, 5, C_RED);
	text(s, &font_mid, 34, 21 - font_mid.h / 2, t, C_TEXT);
}

void ui_text_top(Surface s, int x, int y, const char *t) { text(s, &font_mid, x, y, t, C_TEXT); }

static bool in(Rect r, int x, int y) { return x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h; }

Button ui_hit(int x, int y, bool outside)
{
	static const struct { const Rect *r; Button b; } one[] = {
		{&R_STATUS, BTN_MIC}, {&R_REC, BTN_REC}, {&R_DOWN, BTN_GAIN_DOWN}, {&R_UP, BTN_GAIN_UP}, {&R_AUTO, BTN_AUTO},
		{&R_CAM, BTN_CAMERA}, {&R_MODE, BTN_MODE}, {&R_OUTSIDE, BTN_OUTSIDE}, {&R_GALLERY, BTN_GALLERY}, {&R_PHOTO, BTN_PHOTO} },
	two[] = { {&R_HEAD, BTN_BACK}, {&R_SWITCH, BTN_SWITCH}, {&R_SOURCE, BTN_SOURCE}, {&R_HOTKEY, BTN_HOTKEY} };
	if (outside) { for (int i = 0; i < 4; i++) if (in(*two[i].r, x, y)) return two[i].b; }
	else for (int i = 0; i < 10; i++) if (in(*one[i].r, x, y)) return one[i].b;
	return BTN_NONE;
}

// ------------------------------------------------------------------- gallery
static const Rect R_BAR  = { 20, 88, 280, 14 };
static const Rect R_PREV = { 10, 140, 92, 36 }, R_PLAY = { 110, 140, 100, 36 }, R_NEXT = { 218, 140, 92, 36 };
static const Rect R_SEND = { 10, 183, 300, 30 };
static const Rect R_LEFT = { 10, 215, 90, 25 }, R_RIGHT = { 220, 215, 90, 25 };
static Rect tab_at(int i)  { return (Rect){ 10 + i * 76, 28, 72, 24 }; }
static Rect tile_at(int i) { return (Rect){ 10 + i % 3 * 102, 57 + i / 3 * 79, 96, 75 }; }

static void backdrop_or(Surface s) { if (backdrop && s.w == 320) memcpy(s.px, backdrop, 320 * 240 * 2); else ui_clear(s, RGB(190, 216, 236)); }

static int text_cut(Surface s, const Font *f, int x, int y, int w, const char *t, uint16_t c)     // ends in ".." if too long
{
	char b[64];
	snprintf(b, sizeof b, "%s", t);
	int n = (int)strlen(b);
	if (text_w(f, b) > w || strlen(t) >= sizeof b)
		for (; n > 1; n--) { b[n] = 0; if (n < (int)sizeof b - 3) { b[n] = b[n + 1] = '.'; b[n + 2] = 0; if (text_w(f, b) <= w) break; } }
	return text(s, f, x, y, b, c);
}

static void triangle(Surface s, int x, int y, int r, uint16_t c)       // points right
{
	for (int i = 0; i < 2 * r; i++) { int h = r - i / 2; fill(s, x - r + i + r / 3, y - h, 1, 2 * h + 1, c); }
}

void ui_draw_wait(Surface s, const char *t)
{
	backdrop_or(s);
	centred(s, &font_mid, (Rect){ 0, 100, s.w, 40 }, t, C_TEXT);
}

// ---------------------------------------------------------------- photo mode
static const Rect R_SHOOT = { 10, 180, 300, 34 };
static Rect photo_at(int i) { return (Rect){ 10 + i % 3 * 102, 27 + i / 3 * 38, 96, 35 }; }

void ui_draw_photo(Surface s, const PhotoView *v)
{
	backdrop_or(s);
	title(s, "Photo", "B  Back");
	for (int i = 0; i < UI_PHOTO_TILES; i++) {
		const PhotoTile *t = &v->tile[i];
		const Rect r = photo_at(i), a = { r.x, r.y + 1, r.w, 16 }, b = { r.x, r.y + 17, r.w, 16 };
		const bool on = i == v->sel;
		if (on) glass(s, r, 8, C_DEEP, 30, 28); else glass(s, r, 8, C_WHITE, 20, 12);
		centred(s, &font_small, a, t->label, on ? C_WHITE : C_DIM);
		centred(s, &font_small, b, t->value, on ? C_WHITE : t->changed ? C_DEEP : C_TEXT);
	}
	glass(s, R_SHOOT, 14, C_WHITE, 24, 15);
	knob(s, R_SHOOT.x + 24, R_SHOOT.y + 17, 12, !v->waiting);
	text(s, &font_mid, R_SHOOT.x + 46, R_SHOOT.y + 17 - font_mid.h / 2, v->waiting ? "Hold still..." : "A  Take a photo", C_TEXT);
	right(s, &font_small, R_SHOOT.x + 290, R_SHOOT.y + 17 - font_small.h / 2, "Y  -     X  +", C_DIM);
	text(s, &font_small, 14, 219, v->message, v->message_is_error ? C_WINE : C_TEXT);
}

void ui_draw_count(Surface s, int seconds)
{
	char t[8];
	const Rect r = { s.w / 2 - 34, 14, 68, 46 };
	snprintf(t, sizeof t, "%d", seconds);
	glass(s, r, 18, C_WHITE, 26, 20);
	centred(s, &font_big, r, t, C_TEXT);
}

int ui_hit_photo(int x, int y)
{
	if (in(R_HEAD, x, y)) return PHOTO_BACK;
	if (in(R_SHOOT, x, y)) return PHOTO_SHOOT;
	for (int i = 0; i < UI_PHOTO_TILES; i++) if (in(photo_at(i), x, y)) return i;
	return PHOTO_NONE;
}

void ui_draw_gallery(Surface s, const GalleryView *v)
{
	static const char *const tabs[4] = { "All", "Videos", "Pictures", "Audio" };
	backdrop_or(s);
	title(s, "Gallery", "B  Back");
	for (int i = 0; i < 4; i++) {
		Rect r = tab_at(i);
		if (i == v->tab) glass(s, r, 10, C_DEEP, 30, 28); else PANE(r);
		centred(s, &font_small, r, tabs[i], i == v->tab ? C_WHITE : C_TEXT);
	}
	if (!v->tile[0].there) centred(s, &font_mid, (Rect){ 0, 110, 320, 40 }, "Nothing here yet", C_TEXT);
	for (int i = 0; i < UI_TILES; i++) {
		const Tile *t = &v->tile[i];
		Rect r = tile_at(i), p = { r.x + 4, r.y + 4, UI_THUMB_W, UI_THUMB_H };
		if (!t->there) continue;
		if (i == v->sel) glass(s, (Rect){ r.x - 2, r.y - 2, r.w + 4, r.h + 4 }, 8, C_DEEP, 30, 28); else glass(s, r, 6, C_WHITE, 22, 16);
		if (t->thumb) for (int x = 0; x < p.w; x++) memcpy(at(s, p.x + x, p.y + p.h - 1), t->thumb + x * p.h, p.h * 2);
		else fill(s, p.x, p.y, p.w, p.h, RGB(150, 190, 222));
		if (t->kind == 2) logo(s, p.x + p.w / 2, p.y + p.h / 2, 16, C_WHITE);
		if (t->kind == 0) { disc(s, p.x + 13, p.y + p.h - 13, 9, C_WHITE); triangle(s, p.x + 13, p.y + p.h - 13, 5, C_DEEP); }
		text_cut(s, &font_small, p.x, r.y + 55, p.w, t->label, i == v->sel ? C_WHITE : C_TEXT);
	}
	char n[24];
	snprintf(n, sizeof n, "%d / %d", v->page, v->pages);
	if (v->message) { text(s, &font_small, 14, 219, v->message, C_TEXT); return; }
	if (v->page > 1) text(s, &font_small, 14, 219, "L  Newer", C_TEXT);
	centred(s, &font_small, (Rect){ 100, 219, 120, font_small.h }, n, C_TEXT);
	if (v->page < v->pages) right(s, &font_small, 306, 219, "R  Older", C_TEXT);
}

void ui_draw_player(Surface s, const PlayerView *v)
{
	char t[24];
	backdrop_or(s);
	title(s, "Gallery", "B  Back");
	PANE(((Rect){ 10, 30, 300, 48 }));
	text_cut(s, &font_mid, 20, 32, 280, v->name, C_TEXT);
	text(s, &font_small, 20, 55, v->info, C_DIM);
	if (v->moving) {
		int w = v->len > 0 ? (int)(R_BAR.w * v->pos / v->len) : 0;
		if (w > R_BAR.w) w = R_BAR.w;
		fill(s, R_BAR.x, R_BAR.y + 4, R_BAR.w, 6, RGB(150, 182, 210));
		fill(s, R_BAR.x, R_BAR.y + 4, w, 6, C_DEEP);
		disc(s, R_BAR.x + w, R_BAR.y + 6.5f, 8, C_WHITE);
		disc(s, R_BAR.x + w, R_BAR.y + 6.5f, 5, C_DEEP);
		snprintf(t, sizeof t, "%d:%02d", (int)v->pos / 60, (int)v->pos % 60);
		text(s, &font_small, R_BAR.x, 107, t, C_TEXT);
		snprintf(t, sizeof t, "%d:%02d", (int)(v->len + .5) / 60, (int)(v->len + .5) % 60);
		right(s, &font_small, R_BAR.x + R_BAR.w, 107, t, C_TEXT);
		glass(s, R_PLAY, 14, C_WHITE, 24, 15);
		centred(s, &font_mid, R_PLAY, v->playing ? "A  Pause" : "A  Play", C_TEXT);
	}
	PANE(R_PREV); centred(s, &font_mid, R_PREV, "L  Newer", C_TEXT);
	PANE(R_NEXT); centred(s, &font_mid, R_NEXT, "R  Older", C_TEXT);
	PANE(R_SEND); centred(s, &font_mid, R_SEND, "X  Send to phone", C_TEXT);
	text(s, &font_small, 14, 219, v->message ? v->message : v->moving ? "D-pad left / right: 5 seconds back / on" : "", v->message ? C_WINE : C_TEXT);
}

void ui_draw_caption(Surface s, const char *name, const char *info)
{
	Rect r = { 8, 194, s.w - 16, 38 };
	glass(s, r, 12, C_WHITE, 27, 24);
	int x = s.w - 20 - text_w(&font_small, info);
	text_cut(s, &font_mid, 20, 213 - font_mid.h / 2, x - 30, name, C_TEXT);
	text(s, &font_small, x, 213 - font_small.h / 2, info, C_TEXT);
}

void ui_draw_cover(Surface s, const char *name, const char *info)
{
	backdrop_or(s);
	logo(s, s.w / 2, 90, 44, C_WHITE);
	int w = text_w(&font_mid, name);
	text_cut(s, &font_mid, w < s.w - 40 ? (s.w - w) / 2 : 20, 156, s.w - 40, name, C_TEXT);
	centred(s, &font_small, (Rect){ 0, 184, s.w, 20 }, info, C_TEXT);
}

GalleryButton ui_hit_gallery(int x, int y)
{
	if (in(R_HEAD, x, y)) return GB_BACK;
	for (int i = 0; i < 4; i++) if (in(tab_at(i), x, y)) return (GalleryButton)(GB_TAB0 + i);
	for (int i = 0; i < UI_TILES; i++) if (in(tile_at(i), x, y)) return (GalleryButton)(GB_TILE0 + i);
	return in(R_LEFT, x, y) ? GB_PREV : in(R_RIGHT, x, y) ? GB_NEXT : GB_NONE;
}

double ui_bar_at(int x) { double p = (double)(x - R_BAR.x) / R_BAR.w; return p < 0 ? 0 : p > 1 ? 1 : p; }

GalleryButton ui_hit_player(int x, int y)
{
	const Rect bar = { R_BAR.x - 14, R_BAR.y - 12, R_BAR.w + 28, R_BAR.h + 24 };
	return in(R_HEAD, x, y) ? GB_BACK : in(bar, x, y) ? GB_BAR : in(R_PREV, x, y) ? GB_PREV : in(R_PLAY, x, y) ? GB_PLAY : in(R_NEXT, x, y) ? GB_NEXT :
	       in(R_SEND, x, y) ? GB_SEND : GB_NONE;
}

void ui_draw_send(Surface s, const SendView *v)
{
	backdrop_or(s);
	title(s, "Send to phone", "B  Back");
	PANE(((Rect){ 10, 30, 300, 88 }));
	text_cut(s, &font_mid, 20, 33, 280, v->name, C_TEXT);
	if (!v->ready) {
		text(s, &font_small, 20, 57, "The 3DS sends files over Wi-Fi. Set it up in the", C_TEXT);
		text(s, &font_small, 20, 75, "System Settings, under Internet Settings.", C_TEXT);
		text(s, &font_small, 20, 93, "Your phone's hotspot (2.4 GHz) works, too.", C_TEXT);
	} else {
	text(s, &font_small, 20, 57, "1.  Phones must be in the same Wi-Fi as the 3DS", C_TEXT);
	text(s, &font_small, 20, 75, "2.  Scan the code above with the camera", C_TEXT);
	text(s, &font_small, 20, 93, "3.  Tap Save on the phone", C_TEXT);
	}
	centred(s, &font_small, (Rect){ 0, 122, 320, 18 }, v->ready ? "Private: only who scans the code can open the file" : "", C_DIM);
	PANE(((Rect){ 10, 146, 300, 60 }));
	if (v->part >= 0) {
		fill(s, 22, 158, 276, 8, RGB(150, 182, 210));
		fill(s, 22, 158, (int)(276 * (v->part > 1 ? 1 : v->part)), 8, C_DEEP);
	}
	centred(s, &font_mid, (Rect){ 10, v->part >= 0 ? 174 : 164, 300, 24 }, v->status, C_TEXT);
	text(s, &font_small, 14, 219, v->ready ? "Keep this open. Going back ends the link." : "", C_TEXT);
}

bool ui_draw_qr(Surface s, const char *t)
{
	enum { V = 6 };
	uint8_t tmp[qrcodegen_BUFFER_LEN_FOR_VERSION(V)], qr[qrcodegen_BUFFER_LEN_FOR_VERSION(V)];
	backdrop_or(s);
	if (!qrcodegen_encodeText(t, tmp, qr, qrcodegen_Ecc_LOW, 1, V, qrcodegen_Mask_AUTO, true)) return false;
	int n = qrcodegen_getSize(qr), k = 240 / (n + 6), x0 = (s.w - n * k) / 2, y0 = (240 - n * k) / 2;
	const int edge = 4 * k < y0 ? 4 * k : y0;
	fill(s, x0 - 4 * k, y0 - edge, (n + 8) * k, n * k + 2 * edge, C_WHITE);
	for (int y = 0; y < n; y++) for (int x = 0; x < n; x++)
		if (qrcodegen_getModule(qr, x, y)) fill(s, x0 + x * k, y0 + y * k, k, k, 0);
	return true;
}

// ------------------------------------------------------------ camera preview
static int16_t t_rv[256], t_gu[256], t_gv[256], t_bu[256];
static uint8_t clip8[768];
static bool tables;

void ui_draw_frame(Surface s, const uint8_t *yuyv, int w, int h, bool mirror)
{
	if (!tables) {
		for (int i = 0; i < 256; i++) {
			t_rv[i] = (int16_t)((359 * (i - 128)) >> 8);
			t_gu[i] = (int16_t)((-88 * (i - 128)) >> 8);
			t_gv[i] = (int16_t)((-183 * (i - 128)) >> 8);
			t_bu[i] = (int16_t)((454 * (i - 128)) >> 8);
		}
		for (int i = 0; i < 768; i++) clip8[i] = i < 256 ? 0 : i < 512 ? (uint8_t)(i - 256) : 255;
		tables = true;
	}
	const int step = w >= 640 ? 2 : 1, stride = w * 2;
	const int skip = step == 1 && w > s.w ? (w - s.w) / 2 & ~1 : 0;      // 480 wide: show the middle 400
	const int ow = skip ? s.w : w / step, x0 = (s.w - ow) / 2;
	yuyv += skip * 2;
	if (x0 > 0 && backdrop) {                     // pale margins instead of black bars
		memcpy(s.px, backdrop, x0 * 480);
		memcpy(s.px + (x0 + ow) * 240, backdrop + (320 - x0) * 240, x0 * 480);
	} else if (x0 > 0) { fill(s, 0, 0, x0, 240, C_BLACK); fill(s, x0 + ow, 0, s.w - x0 - ow, 240, C_BLACK); }

	// one source pair (Y0 U Y1 V) covers two output columns, or one when halving
	for (int col = 0; col < ow; col += step == 1 ? 2 : 1) {
		const uint8_t *p = yuyv + (step == 1 ? col * 2 : col * 4) + (h - 1) * stride;
		int c0 = mirror ? ow - 1 - col : col;
		int c1 = mirror ? c0 - 1 : c0 + 1;
		uint16_t *d0 = s.px + (x0 + c0) * 240, *d1 = s.px + (x0 + c1) * 240;
		for (int y = 0; y < 240; y++, p -= stride * step) {
			int u = p[1], v = p[3];
			int r = 256 + t_rv[v], g = 256 + t_gu[u] + t_gv[v], b = 256 + t_bu[u];
			int l = p[0];
			d0[y] = (uint16_t)((clip8[r + l] >> 3) << 11 | (clip8[g + l] >> 2) << 5 | clip8[b + l] >> 3);
			if (step == 1) {
				l = p[2];
				d1[y] = (uint16_t)((clip8[r + l] >> 3) << 11 | (clip8[g + l] >> 2) << 5 | clip8[b + l] >> 3);
			}
		}
	}
}
