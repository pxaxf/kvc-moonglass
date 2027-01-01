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

typedef Part Rect;
static const uint16_t *backdrop;
void ui_set_backdrop(const uint16_t *px) { backdrop = px; }

// --------------------------------------------------------- turned or not
static inline int width(Surface s)  { return s.turned ? 240 : s.w; }
static inline int height(Surface s) { return s.turned ? s.w : 240; }

static inline uint16_t *at(Surface s, int x, int y)
{
	return s.turned == 0 ? s.px + x * 240 + (239 - y) : s.turned == 1 ? s.px + (s.w - 1 - y) * 240 + (239 - x) : s.px + y * 240 + x;
}

void ui_point(int turned, int *x, int *y)
{
	const int px = *x, py = *y;
	if (turned == 1) { *x = py; *y = 319 - px; }
	if (turned == 2) { *x = 239 - py; *y = px; }
}

uint32_t ui_dpad(int turned, uint32_t k)
{
	enum { RIGHT = 1 << 4, LEFT = 1 << 5, UP = 1 << 6, DOWN = 1 << 7 };
	static const uint32_t to[3][4] = { { RIGHT, LEFT, UP, DOWN }, { UP, DOWN, LEFT, RIGHT }, { DOWN, UP, RIGHT, LEFT } };
	k |= k >> 24 & 0xF0;                                    // the Circle Pad counts as D-pad
	uint32_t r = k & 0x0FFFFF0Fu;
	for (int i = 0; i < 4; i++) if (k & (1u << (4 + i))) r |= to[turned][i];
	return r;
}

static void fill(Surface s, int x, int y, int w, int h, uint16_t c)
{
	if (x < 0) { w += x; x = 0; }
	if (y < 0) { h += y; y = 0; }
	if (x + w > width(s)) w = width(s) - x;
	if (y + h > height(s)) h = height(s) - y;
	if (w <= 0 || h <= 0) return;
	if (s.turned) {
		for (int j = 0; j < h; j++) { uint16_t *p = at(s, s.turned == 1 ? x + w - 1 : x, y + j); for (int i = 0; i < w; i++) p[i] = c; }
		return;
	}
	for (int i = 0; i < w; i++) {
		uint16_t *p = at(s, x + i, y + h - 1);
		for (int j = 0; j < h; j++) p[j] = c;
	}
}

void ui_clear(Surface s, uint16_t c) { fill(s, 0, 0, width(s), height(s), c); }

static inline uint16_t mix(uint16_t bg, uint16_t fg, int a)  // a: 0..32
{
	uint32_t b = (bg | (uint32_t)bg << 16) & 0x07E0F81F, f = (fg | (uint32_t)fg << 16) & 0x07E0F81F;
	b = (b + (((f - b) * (uint32_t)a) >> 5)) & 0x07E0F81F;
	return (uint16_t)(b | b >> 16);
}

static inline void blend(Surface s, int x, int y, uint16_t c, int a)
{
	if (a <= 0 || x < 0 || y < 0 || x >= width(s) || y >= height(s)) return;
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


// ------------------------------------------------------------- panes and keys
static int press_x = -1, press_y = -1;
void ui_press(int x, int y) { press_x = x; press_y = y; }
static bool in(Rect r, int x, int y) { return x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h; }

typedef enum { LOOK_PLAIN, LOOK_MAIN, LOOK_CHOSEN } Look;
static uint16_t pane(Surface s, Rect r, Look k)             // returns the colour for text on it
{
	const bool held = in(r, press_x, press_y);
	if (k == LOOK_CHOSEN) { glass(s, r, 10, held ? C_TEXT : C_DEEP, 30, 28); return C_WHITE; }
	if (held) glass(s, r, k == LOOK_MAIN ? 14 : 10, C_ICE, 30, 26);
	else if (k == LOOK_MAIN) glass(s, r, 14, C_WHITE, 26, 17);
	else glass(s, r, 10, C_WHITE, 19, 11);
	return C_TEXT;
}
// For things that only show something: does not light up.
static void panel(Surface s, Rect r) { glass(s, r, 10, C_WHITE, 17, 9); }

// The button to press, drawn like one: a round letter, or a long one for SELECT.
static int key_w(const char *k) { return k[1] ? text_w(&font_small, k) + 12 : 18; }
static void key(Surface s, int x, int cy, const char *k, bool inverse, bool dim)
{
	const uint16_t back = inverse ? C_WHITE : dim ? RGB(134, 164, 192) : C_DEEP, ink = inverse ? C_DEEP : C_WHITE;
	const int w = key_w(k);
	if (!k[1]) disc(s, x + 8.5f, cy, 8.5f, back);
	else {
		disc(s, x + 8, cy, 8, back); disc(s, x + w - 9, cy, 8, back);
		fill(s, x + 8, cy - 8, w - 16, 17, back);
	}
	text(s, &font_small, x + (w - text_w(&font_small, k)) / 2, cy - 9, k, ink);
}

enum { PAD_H, PAD_V };                                      // the D-pad, left / right or up / down lit
static void pad(Surface s, int cx, int cy, int dir, bool dim)
{
	const uint16_t c = dim ? RGB(134, 164, 192) : C_DEEP, off = RGB(150, 182, 210);
	fill(s, cx - 2, cy - 8, 5, 17, dir == PAD_V ? c : off);
	fill(s, cx - 8, cy - 2, 17, 5, dir == PAD_H ? c : off);
	fill(s, cx - 2, cy - 2, 5, 5, c);
}

// [key] Text in the middle of a pane.
static void key_text(Surface s, Rect r, const char *k, const Font *f, const char *t, uint16_t c)
{
	const int kw = k ? key_w(k) + 6 : 0, x = r.x + (r.w - kw - text_w(f, t)) / 2, cy = r.y + r.h / 2;
	if (k) key(s, x, cy, k, c == C_WHITE, c == C_DIM);
	text(s, f, x + kw, cy - f->h / 2, t, c);
}

// The shape of the picture as a small frame.
static void frame_icon(Surface s, int cx, int cy, int shape, uint16_t c)
{
	const int w = shape == SHAPE_WIDE ? 17 : 11, h = shape == SHAPE_WIDE ? 11 : 17, x = cx - w / 2, y = cy - h / 2;
	fill(s, x, y, w, 2, c); fill(s, x, y + h - 2, w, 2, c);
	fill(s, x, y, 2, h, c); fill(s, x + w - 2, y, 2, h, c);
}

static void paper(Surface s) { if (backdrop && s.w == 320) memcpy(s.px, backdrop, 320 * 240 * 2); else ui_clear(s, RGB(190, 216, 236)); }

static void title(Surface s, const char *t, const char *r)
{
	const int cy = s.turned ? 19 : 14;
	logo(s, 19, cy, 9, C_DEEP);
	text(s, &font_mid, 34, cy - font_mid.h / 2, t, C_TEXT);
	if (r) right(s, &font_small, width(s) - 12, cy - font_small.h / 2, r, C_DIM);
}
static const Rect R_BACK = { 236, 0, 84, 28 };
static void title_back(Surface s, const char *t)
{
	title(s, t, NULL);
	const uint16_t c = in(R_BACK, press_x, press_y) ? C_DEEP : C_TEXT;
	key(s, 260, 14, "B", false, false);
	text(s, &font_small, 282, 5, "Back", c);
}

// News and hints slide over the title, in two lines if one is too short.
static void toast(Surface s, const char *t, bool error)
{
	if (!t || !*t) return;
	const int room = width(s) - 30;
	char a[96], *b = NULL;
	snprintf(a, sizeof a, "%s", t);
	if (text_w(&font_small, a) > room) {
		char *best = NULL;
		for (char *p = a; *p; p++) if (*p == ' ') { *p = 0; if (text_w(&font_small, a) <= room) best = p; *p = ' '; }
		if (best) { *best = 0; b = best + 1; }
	}
	const Rect r = { 5, 2, width(s) - 10, b || s.turned ? 42 : 25 };
	const uint16_t c = error ? C_WINE : C_TEXT;
	glass(s, r, 10, C_WHITE, 31, 29);
	const int y = r.y + (r.h - (b ? 36 : 18)) / 2;
	fill(s, r.x + 5, r.y + 7, 3, r.h - 14, error ? C_RED : C_DEEP);
	text_cut(s, &font_small, 17, y, room, a, c);
	if (b) text_cut(s, &font_small, 17, y + 18, room, b, c);
}

// ------------------------------------------------------- the bar on all pages
static Rect tab_rect(int i, int turned)
{
	return turned ? (Rect){ 3 + i * 59, 285, 57, 31 } : (Rect){ 27 + i * 67, 207, 65, 30 };
}
static void tabs(Surface s, int now, bool locked)
{
	static const char *const name[TAB_COUNT] = { "Gallery", "Video", "Photo", "Outside" };
	const int y = s.turned ? 280 : 203, cy = s.turned ? 300 : 222;
	for (int x = 0; x < width(s); x++) {
		for (int j = y; j < height(s); j++) blend(s, x, j, C_WHITE, 13);
		blend(s, x, y, C_WHITE, 20);
	}
	if (!s.turned) { key(s, 5, cy, "L", false, locked || now == 0); key(s, 297, cy, "R", false, locked || now == TAB_COUNT - 1); }
	for (int i = 0; i < TAB_COUNT; i++) {
		const Rect r = tab_rect(i, s.turned);
		uint16_t c = locked ? C_DIM : C_TEXT;
		if (i == now) { glass(s, r, 13, C_DEEP, 31, 29); c = C_WHITE; }
		else if (!locked && in(r, press_x, press_y)) glass(s, r, 13, C_WHITE, 26, 22);
		centred(s, &font_small, r, name[i], c);
	}
}
int ui_hit_tab(int x, int y, int turned)
{
	for (int i = 0; i < TAB_COUNT; i++) {
		Rect r = tab_rect(i, turned);
		r.y -= 4; r.h += 8;                                     // down to the edge of the screen
		if (in(r, x, y)) return i;
	}
	return -1;
}

// --------------------------------------------------------------- video page
typedef struct { Rect mic, down, up, level, automatic, rec, tile[3]; } VideoPage;
static const VideoPage video_page[2] = {
	{ { 8, 30, 304, 54 }, { 8, 90, 46, 34 }, { 152, 90, 46, 34 }, { 8, 90, 190, 34 }, { 204, 90, 108, 34 },
	  { 8, 130, 116, 68 }, { { 130, 130, 57, 68 }, { 192, 130, 57, 68 }, { 254, 130, 58, 68 } } },
	{ { 8, 46, 224, 54 }, { 8, 106, 42, 36 }, { 108, 106, 42, 36 }, { 8, 106, 142, 36 }, { 156, 106, 76, 36 },
	  { 8, 148, 224, 62 }, { { 8, 216, 71, 60 }, { 84, 216, 72, 60 }, { 161, 216, 71, 60 } } },
};

// The meter shows where the voice should be instead of decibels.
static void meter(Surface s, Rect r, const UiState *u)
{
	const Rect m = { r.x + 12, r.y + 25, r.w - 24, 10 };        // -54 .. 0 dBFS
	const int from = m.w * 36 / 54, to = m.w * 50 / 54, y = m.y + 9;       // good: -18 .. -4
	fill(s, m.x, m.y, m.w, m.h, RGB(176, 200, 220));
	fill(s, m.x + from, m.y, to - from, m.h, RGB(132, 178, 218));
	int bar = level_bar(u->peak, m.w), hold = level_bar(u->hold, m.w);
	fill(s, m.x, m.y, bar < to ? bar : to, m.h, C_DEEP);
	if (bar > to) fill(s, m.x + to, m.y, bar - to, m.h, C_RED);
	if (hold > 4) fill(s, m.x + hold - 2, m.y - 1, 2, m.h + 2, C_TEXT);
	text(s, &font_small, m.x, y, "Quiet", C_DIM);
	int good = m.x + (from + to - text_w(&font_small, "Good")) / 2;
	const int most = m.x + m.w - text_w(&font_small, "Loud") - 8 - text_w(&font_small, "Good");
	text(s, &font_small, good < most ? good : most, y, "Good", C_TEXT);
	right(s, &font_small, m.x + m.w, y, "Loud", u->clip ? C_RED : C_DIM);
}

static void tile(Surface s, Rect r, const char *k, const char *value, const char *label, int shape, bool locked)
{
	const uint16_t c = pane(s, r, LOOK_PLAIN);
	const int gap = (r.h - 18 - 20 - 17) / 3, ky = r.y + gap + 10, cx = r.x + r.w / 2;
	const int side = shape >= 0 ? 13 : 0;
	if (k) key(s, cx - 9 - side, ky, k, false, locked); else pad(s, cx, ky, PAD_H, locked);
	if (shape >= 0) frame_icon(s, cx + side, ky, shape, locked ? C_DIM : C_TEXT);
	centred(s, &font_mid, (Rect){ r.x, r.y + gap + 18, r.w, 23 }, value, locked ? C_DIM : c);
	centred(s, &font_small, (Rect){ r.x, r.y + r.h - 20, r.w, 18 }, label, C_DIM);
}

static void video(Surface s, const UiState *u)
{
	char t[56];
	const VideoPage *p = &video_page[s.turned != 0];
	const bool locked = u->recording || u->saving;
	title(s, "KvC Moonglass", s.turned ? u->version : (snprintf(t, sizeof t, "Version %s", u->version), t));

	if (locked) panel(s, p->mic); else pane(s, p->mic, LOOK_PLAIN);
	const char *st = !u->mic_ok ? "No microphone"
	               : u->jack_failed ? "Jack mic not set"
	               : u->jack_on || u->want_jack ? (u->jack_half ? "Jack, half plugged" : "Audio jack") : "3DS mic";
	text(s, &font_mid, p->mic.x + 12, p->mic.y + 1, st, u->mic_ok && !u->jack_failed ? C_TEXT : C_WINE);
	const int mx = p->mic.x + p->mic.w - 12;
	if (!s.turned) { right(s, &font_small, mx, p->mic.y + 4, "Change", C_DIM); key(s, mx - 64, p->mic.y + 13, "B", false, locked); }
	else key(s, mx - 18, p->mic.y + 12, "B", false, locked);
	meter(s, p->mic, u);

	panel(s, p->level);
	for (int i = 0; i < 2; i++) {
		const Rect r = i ? p->up : p->down;
		if (in(r, press_x, press_y)) glass(s, r, 10, C_ICE, 30, 26);
		fill(s, r.x + r.w / 2 - 6, r.y + r.h / 2 - 1, 13, 3, C_DEEP);
		if (i) fill(s, r.x + r.w / 2 - 1, r.y + r.h / 2 - 6, 3, 13, C_DEEP);
	}
	const int lx = p->down.x + p->down.w, lw = p->up.x - lx;
	snprintf(t, sizeof t, "%d", u->gain);
	if (!s.turned) {
		pad(s, lx + 8, p->level.y + 17, PAD_V, false);
		text(s, &font_small, lx + 22, p->level.y + 8, "Mic", C_DIM);
		right(s, &font_mid, lx + lw - 4, p->level.y + 5, t, C_TEXT);
	} else {
		centred(s, &font_small, (Rect){ lx, p->level.y, lw, 17 }, "Mic", C_DIM);
		centred(s, &font_mid, (Rect){ lx, p->level.y + 13, lw, 22 }, t, C_TEXT);
	}
	const uint16_t ac = pane(s, p->automatic, u->autogain ? LOOK_CHOSEN : LOOK_PLAIN);
	key_text(s, p->automatic, u->autogain || s.turned ? NULL : "SELECT", &font_small, u->autogain ? (s.turned ? "Talk now" : "Keep talking...") : "Auto", ac);

	const Rect r = p->rec;
	if (u->recording) {
		glass(s, r, 14, in(r, press_x, press_y) ? C_WINE : C_RED, 28, 31);
		snprintf(t, sizeof t, "%02d:%02d", u->seconds / 60, u->seconds % 60);
		centred(s, &font_big, (Rect){ r.x, r.y + 1, r.w, 42 }, t, C_WHITE);
		key_text(s, (Rect){ r.x, r.y + r.h - 25, r.w, 20 }, "A", &font_small, "Stop", C_WHITE);
	} else {
		pane(s, r, LOOK_MAIN);
		if (s.turned) {
			knob(s, r.x + 44, r.y + r.h / 2, 21, !u->saving);
			if (!u->saving) key(s, r.x + 84, r.y + r.h / 2, "A", false, false);
			text(s, &font_mid, r.x + 108, r.y + r.h / 2 - 11, u->saving ? "Saving" : "Record", C_TEXT);
		} else {
			knob(s, r.x + r.w / 2, r.y + 23, 17, !u->saving);
			key_text(s, (Rect){ r.x, r.y + 43, r.w, 22 }, u->saving ? NULL : "A", &font_mid, u->saving ? "Saving" : "Record", C_TEXT);
		}
	}
	tile(s, p->tile[0], "X", u->front_camera ? "Selfie" : "Back", "Camera", -1, locked);
	tile(s, p->tile[1], "Y", u->shape == SHAPE_WIDE ? "Wide" : "9:16", shape_turned(u->shape) ? "Turned" : "Shape", u->shape, locked);
	snprintf(t, sizeof t, "%d fps", u->fps);
	tile(s, p->tile[2], NULL, t, u->mode, -1, locked);
	tabs(s, TAB_VIDEO, locked);
}

// ------------------------------------------------------------- outside page
static const Rect R_SWITCH = { 8, 30, 304, 50 }, R_SOURCE = { 8, 86, 180, 52 }, R_HOTKEY = { 194, 86, 118, 52 };
static void outside(Surface s, const UiState *u)
{
	title(s, "Record outside the app", NULL);
	const uint16_t c = pane(s, R_SWITCH, u->outside_on ? LOOK_CHOSEN : LOOK_MAIN), d = u->outside_on ? C_WHITE : C_DIM;
	key(s, 20, 55, "A", u->outside_on, false);
	text(s, &font_mid, 48, 32, u->outside_busy ? "One moment..." : u->outside_on ? "Turn off" : "Turn on", c);
	text(s, &font_small, 48, 55, u->outside_on ? "Ready in games and the HOME Menu" : "Then works in games and the HOME Menu", d);
	const struct { Rect r; const char *k, *label, *value; } two[2] = {
		{ R_SOURCE, "X", "Record", u->source }, { R_HOTKEY, "Y", "Start, stop", u->hotkey } };
	for (int i = 0; i < 2; i++) {
		const Rect r = two[i].r;
		pane(s, r, LOOK_PLAIN);
		key(s, r.x + 8, r.y + 14, two[i].k, false, false);
		text(s, &font_small, r.x + 32, r.y + 5, two[i].label, C_DIM);
		text(s, &font_mid, r.x + 10, r.y + 25, two[i].value, C_TEXT);
	}
	text(s, &font_small, 12, 143, "Press both buttons in any game to start or stop.", C_TEXT);
	text(s, &font_small, 12, 161, "Light: red while recording, green when saved,", C_DIM);
	text(s, &font_small, 12, 179, "three red blinks if it did not work.", C_DIM);
	tabs(s, TAB_OUTSIDE, false);
}

void ui_draw_bottom(Surface s, const UiState *u)
{
	paper(s);
	if (u->outside_page) outside(s, u); else video(s, u);
	toast(s, u->message, u->message_is_error);
}

static void chip(Surface s, int x, int y, const char *t)
{
	const Rect r = { x, y, text_w(&font_small, t) + 20, 22 };
	glass(s, r, 11, C_WHITE, 24, 18);
	text(s, &font_small, x + 10, y + 2, t, C_TEXT);
}

void ui_draw_overlay(Surface s, const UiState *u)
{
	char t[40];
	if (u->recording) {
		snprintf(t, sizeof t, "%02d:%02d", u->seconds / 60, u->seconds % 60);
		const Rect r = { 8, 8, text_w(&font_mid, t) + 38, 26 };
		glass(s, r, 13, C_WHITE, 24, 18);
		disc(s, 22, 21, 5, C_RED);
		text(s, &font_mid, 34, 21 - font_mid.h / 2, t, C_TEXT);
		if (u->dropped_pct >= 10 && u->seconds > 3) { snprintf(t, sizeof t, "Too slow: %d %% repeated", u->dropped_pct); chip(s, 8, 40, t); }
	} else if (u->minutes_left >= 0 && !u->outside_page) {
		snprintf(t, sizeof t, "%d min left", u->minutes_left);
		chip(s, 8, 8, t);
	}
}

void ui_text_top(Surface s, int x, int y, const char *t) { text(s, &font_mid, x, y, t, C_TEXT); }

Button ui_hit(int x, int y, int turned, bool outside_page)
{
	const VideoPage *p = &video_page[turned != 0];
	if (outside_page) return in(R_SWITCH, x, y) ? BTN_SWITCH : in(R_SOURCE, x, y) ? BTN_SOURCE : in(R_HOTKEY, x, y) ? BTN_HOTKEY : BTN_NONE;
	return in(p->mic, x, y) ? BTN_MIC : in(p->rec, x, y) ? BTN_REC : in(p->down, x, y) ? BTN_GAIN_DOWN : in(p->up, x, y) ? BTN_GAIN_UP
	     : in(p->automatic, x, y) ? BTN_AUTO : in(p->tile[0], x, y) ? BTN_CAMERA : in(p->tile[1], x, y) ? BTN_SHAPE
	     : in(p->tile[2], x, y) ? BTN_MODE : BTN_NONE;
}

// --------------------------------------------------------------- photo pages
typedef struct { Rect tile[3], settings, shoot; } PhotoPage;
static const PhotoPage photo_page[2] = {
	{ { { 8, 30, 98, 66 }, { 111, 30, 98, 66 }, { 214, 30, 98, 66 } }, { 8, 102, 304, 34 }, { 8, 142, 304, 56 } },
	{ { { 8, 46, 71, 62 }, { 84, 46, 72, 62 }, { 161, 46, 71, 62 } }, { 8, 114, 224, 38 }, { 8, 158, 224, 116 } },
};
static Rect setting_rect(int i, int turned)
{
	return turned ? (Rect){ 8 + i % 2 * 114, 46 + i / 2 * 39, 110, 36 } : (Rect){ 8 + i % 3 * 103, 30 + i / 3 * 43, 98, 40 };
}

static void arrow(Surface s, int x, int cy, int dir, uint16_t c) { for (int i = 0; i < 5; i++) fill(s, x + (dir < 0 ? i : 4 - i), cy - i, 1, 2 * i + 1, c); }

void ui_draw_photo(Surface s, const PhotoView *v)
{
	char t[48];
	paper(s);
	title(s, v->settings ? "Picture settings" : "Photo", v->settings ? NULL : v->size);
	if (v->settings) {
		if (!s.turned) { key(s, 226, 14, "Y", false, false); key(s, 246, 14, "X", false, false); text(s, &font_small, 270, 5, "Change", C_DIM); }
		for (int i = 0; i < UI_PHOTO_TILES; i++) {
			const PhotoTile *q = &v->tile[i];
			const Rect r = setting_rect(i, s.turned);
			const bool on = i == v->sel;
			const uint16_t c = pane(s, r, on ? LOOK_CHOSEN : LOOK_PLAIN);
			if (!q->value) { centred(s, &font_small, r, q->label, c); continue; }
			centred(s, &font_small, (Rect){ r.x, r.y + r.h / 2 - 18, r.w, 18 }, q->label, on ? C_WHITE : C_DIM);
			centred(s, &font_small, (Rect){ r.x, r.y + r.h / 2 - 1, r.w, 18 }, q->value, on ? C_WHITE : q->changed ? C_DEEP : C_TEXT);
			if (on) { arrow(s, r.x + 6, r.y + r.h / 2 + 8, -1, C_WHITE); arrow(s, r.x + r.w - 11, r.y + r.h / 2 + 8, 1, C_WHITE); }
		}
	} else {
		const PhotoPage *p = &photo_page[s.turned != 0];
		tile(s, p->tile[0], "X", v->camera, "Camera", -1, v->waiting);
		tile(s, p->tile[1], "Y", v->shape, v->shape_label, v->shape_kind, v->waiting);
		tile(s, p->tile[2], NULL, v->timer, "Timer", -1, v->waiting);
		const uint16_t c = pane(s, p->settings, LOOK_PLAIN);
		const int cy = p->settings.y + p->settings.h / 2, x = p->settings.x + 10;
		int tx = x;
		if (!s.turned) { key(s, x, cy, "SELECT", false, v->waiting); tx += key_w("SELECT") + 8; }
		text(s, &font_small, tx, cy - 9, "Picture settings", c);
		if (v->changed) snprintf(t, sizeof t, s.turned ? "%d set" : "%d changed", v->changed); else snprintf(t, sizeof t, "Normal");
		right(s, &font_small, p->settings.x + p->settings.w - 22, cy - 9, t, v->changed ? C_DEEP : C_DIM);
		arrow(s, p->settings.x + p->settings.w - 15, cy, 1, C_DIM);
		const Rect r = p->shoot;
		const char *what = v->waiting ? "Hold still" : "Take photo";
		pane(s, r, LOOK_MAIN);
		if (s.turned) {
			knob(s, r.x + r.w / 2, r.y + 42, 30, !v->waiting);
			key_text(s, (Rect){ r.x, r.y + 82, r.w, 24 }, v->waiting ? "B" : "A", &font_mid, v->waiting ? "Stop timer" : what, C_TEXT);
		} else {
			knob(s, r.x + 84, r.y + r.h / 2, 20, !v->waiting);
			key(s, r.x + 118, r.y + r.h / 2, v->waiting ? "B" : "A", false, false);
			text(s, &font_mid, r.x + 142, r.y + r.h / 2 - 11, v->waiting ? "Stop timer" : what, C_TEXT);
		}
	}
	tabs(s, TAB_PHOTO, v->waiting);
	toast(s, v->message, v->message_is_error);
}

void ui_draw_count(Surface s, int seconds)
{
	char t[8];
	const Rect r = { width(s) / 2 - 34, 14, 68, 46 };
	snprintf(t, sizeof t, "%d", seconds);
	glass(s, r, 18, C_WHITE, 26, 20);
	centred(s, &font_big, r, t, C_TEXT);
}

int ui_hit_photo(int x, int y, int turned, bool settings)
{
	const PhotoPage *p = &photo_page[turned != 0];
	if (settings) {
		for (int i = 0; i < UI_PHOTO_TILES; i++) {
			const Rect r = setting_rect(i, turned);
			if (in(r, x, y)) return (x < r.x + r.w / 2 ? PHOTO_LESS : PHOTO_MORE) + i;
		}
		return PHOTO_NONE;
	}
	for (int i = 0; i < 3; i++) if (in(p->tile[i], x, y)) return PHOTO_CAMERA + i;
	return in(p->settings, x, y) ? PHOTO_SETTINGS : in(p->shoot, x, y) ? PHOTO_SHOOT : PHOTO_NONE;
}

// ------------------------------------------------------------------- gallery
static const Rect R_BAR  = { 20, 92, 280, 14 };
static const Rect R_PREV = { 8, 138, 92, 42 }, R_PLAY = { 106, 138, 108, 42 }, R_NEXT = { 220, 138, 92, 42 };
static Rect send_rect(bool tall) { return (Rect){ 8, 190, tall ? 196 : 304, 42 }; }
static const Rect R_TURN = { 210, 190, 102, 42 };
static Rect kind_rect(int i) { return (Rect){ 30 + i * 71, 3, 68, 24 }; }
static Rect item_rect(int i) { return (Rect){ 8 + i % 3 * 101, 32 + i / 3 * 86, 96, 80 }; }

void ui_draw_wait(Surface s, const char *t)
{
	paper(s);
	centred(s, &font_mid, (Rect){ 0, height(s) / 2 - 20, width(s), 40 }, t, C_TEXT);
}

void ui_draw_gallery(Surface s, const GalleryView *v)
{
	static const char *const kinds[4] = { "All", "Videos", "Pictures", "Audio" };
	paper(s);
	key(s, 8, 15, "X", false, false);
	for (int i = 0; i < 4; i++) {
		const Rect r = kind_rect(i);
		centred(s, &font_small, r, kinds[i], pane(s, r, i == v->tab ? LOOK_CHOSEN : LOOK_PLAIN));
	}
	if (!v->tile[0].there) {
		centred(s, &font_mid, (Rect){ 0, 84, 320, 30 }, "Nothing here yet", C_TEXT);
		centred(s, &font_small, (Rect){ 0, 112, 320, 20 }, "Record a video or take a photo first.", C_DIM);
	}
	for (int i = 0; i < UI_TILES; i++) {
		const Tile *t = &v->tile[i];
		const Rect r = item_rect(i), p = { r.x + 4, r.y + 5, UI_THUMB_W, UI_THUMB_H };
		if (!t->there) continue;
		const uint16_t c = i == v->sel ? (glass(s, (Rect){ r.x - 2, r.y - 2, r.w + 4, r.h + 4 }, 9, C_DEEP, 31, 29), C_WHITE) : pane(s, r, LOOK_PLAIN);
		if (t->thumb) for (int x = 0; x < p.w; x++) memcpy(at(s, p.x + x, p.y + p.h - 1), t->thumb + x * p.h, p.h * 2);
		else fill(s, p.x, p.y, p.w, p.h, RGB(150, 190, 222));
		if (t->kind == 2) logo(s, p.x + p.w / 2, p.y + p.h / 2, 16, C_WHITE);
		if (t->kind == 0) { disc(s, p.x + 13, p.y + p.h - 13, 9, C_WHITE); triangle(s, p.x + 13, p.y + p.h - 13, 5, C_DEEP); }
		text_cut(s, &font_small, p.x, r.y + 58, p.w, t->label, c);
	}
	if (v->pages > 1) {                                          // where in the list this page is
		int h = 166 / v->pages;
		if (h < 14) h = 14;
		fill(s, 313, 32, 4, 166, RGB(150, 182, 210));
		fill(s, 313, 32 + (166 - h) * (v->page - 1) / (v->pages - 1), 4, h, C_DEEP);
	}
	tabs(s, TAB_GALLERY, false);
	toast(s, v->message, false);
}

void ui_draw_player(Surface s, const PlayerView *v)
{
	char t[24];
	paper(s);
	title_back(s, "Gallery");
	panel(s, (Rect){ 8, 30, 304, 50 });
	text_cut(s, &font_mid, 20, 33, 280, v->name, C_TEXT);
	text(s, &font_small, 20, 56, v->info, C_DIM);
	if (v->moving) {
		int w = v->len > 0 ? (int)(R_BAR.w * v->pos / v->len) : 0;
		if (w > R_BAR.w) w = R_BAR.w;
		fill(s, R_BAR.x, R_BAR.y + 4, R_BAR.w, 6, RGB(150, 182, 210));
		fill(s, R_BAR.x, R_BAR.y + 4, w, 6, C_DEEP);
		disc(s, R_BAR.x + w, R_BAR.y + 6.5f, 8, C_WHITE);
		disc(s, R_BAR.x + w, R_BAR.y + 6.5f, 5, C_DEEP);
		snprintf(t, sizeof t, "%d:%02d", (int)v->pos / 60, (int)v->pos % 60);
		text(s, &font_small, R_BAR.x, 112, t, C_TEXT);
		snprintf(t, sizeof t, "%d:%02d", (int)(v->len + .5) / 60, (int)(v->len + .5) % 60);
		right(s, &font_small, R_BAR.x + R_BAR.w, 112, t, C_TEXT);
		if (!v->message) { pad(s, 134, 121, PAD_H, false); text(s, &font_small, 148, 112, "5 s", C_DIM); }
		key_text(s, R_PLAY, "A", &font_mid, v->playing ? "Pause" : "Play", pane(s, R_PLAY, LOOK_MAIN));
	}
	key_text(s, R_PREV, "L", &font_mid, "Newer", pane(s, R_PREV, LOOK_PLAIN));
	key_text(s, R_NEXT, "R", &font_mid, "Older", pane(s, R_NEXT, LOOK_PLAIN));
	const Rect r = send_rect(v->tall);
	key_text(s, r, "X", &font_mid, "Send to phone", pane(s, r, LOOK_PLAIN));
	if (v->tall) key_text(s, R_TURN, "Y", &font_mid, "Turn", pane(s, R_TURN, v->turned ? LOOK_CHOSEN : LOOK_PLAIN));
	// not at the top: the way back must stay free
	if (v->message) centred(s, &font_small, (Rect){ 0, v->moving ? 112 : 96, 320, 18 }, v->message, v->message_is_error ? C_WINE : C_DEEP);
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
	paper(s);
	logo(s, s.w / 2, 90, 44, C_WHITE);
	int w = text_w(&font_mid, name);
	text_cut(s, &font_mid, w < s.w - 40 ? (s.w - w) / 2 : 20, 156, s.w - 40, name, C_TEXT);
	centred(s, &font_small, (Rect){ 0, 184, s.w, 20 }, info, C_TEXT);
}

GalleryButton ui_hit_gallery(int x, int y)
{
	for (int i = 0; i < 4; i++) if (in(kind_rect(i), x, y)) return (GalleryButton)(GB_TAB0 + i);
	for (int i = 0; i < UI_TILES; i++) if (in(item_rect(i), x, y)) return (GalleryButton)(GB_TILE0 + i);
	return GB_NONE;
}

double ui_bar_at(int x) { double p = (double)(x - R_BAR.x) / R_BAR.w; return p < 0 ? 0 : p > 1 ? 1 : p; }

GalleryButton ui_hit_player(int x, int y, bool tall)
{
	const Rect bar = { R_BAR.x - 14, R_BAR.y - 10, R_BAR.w + 28, R_BAR.h + 22 };
	return in(R_BACK, x, y) ? GB_BACK : in(bar, x, y) ? GB_BAR : in(R_PREV, x, y) ? GB_PREV : in(R_PLAY, x, y) ? GB_PLAY : in(R_NEXT, x, y) ? GB_NEXT :
	       in(send_rect(tall), x, y) ? GB_SEND : tall && in(R_TURN, x, y) ? GB_TURN : GB_NONE;
}

void ui_draw_send(Surface s, const SendView *v)
{
	paper(s);
	title_back(s, "Send to phone");
	panel(s, ((Rect){ 10, 30, 300, 88 }));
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
	panel(s, ((Rect){ 10, 146, 300, 60 }));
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
	paper(s);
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

void ui_draw_frame(Surface s, const uint8_t *yuyv, int w, int h, Part p, bool mirror)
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
	(void)h;
	s.turned = 0;
	if (p.h == 240 && p.w > s.w) { p.x += (p.w - s.w) / 2 & ~1; p.w = s.w; }      // 480 wide: show the middle 400, unscaled
	int ow = s.w, oh = p.h * s.w / p.w;
	if (oh > 240) { oh = 240; ow = p.w * 240 / p.h; }
	ow &= ~1; oh &= ~1;
	const int x0 = (s.w - ow) / 2, y0 = (240 - oh) / 2, stride = w * 2;
	static int32_t rows[240];
	for (int y = 0; y < oh; y++) rows[y] = (p.y + (oh - 1 - y) * p.h / oh) * stride;
	for (int x = 0; x < s.w; x++) {                            // pale margins instead of black bars
		uint16_t *d = s.px + x * 240;
		const uint16_t *b = backdrop ? backdrop + x * 320 / s.w * 240 : NULL;
		const bool side = x < x0 || x >= x0 + ow;
		for (int y = 0; y < 240; y++) {
			if (!side && y == y0) y += oh;
			if (y < 240) d[y] = b ? b[y] : RGB(190, 216, 236);
		}
	}
	// one source pair (Y0 U Y1 V) covers two output columns when it is not scaled
	const bool plain = ow == p.w;
	for (int col = 0; col < ow; col += plain ? 2 : 1) {
		const int sx = plain ? p.x + col : p.x + col * p.w / ow, c0 = mirror ? ow - 1 - col : col, c1 = mirror ? c0 - 1 : c0 + 1;
		const uint8_t *base = yuyv + (sx >> 1) * 4;
		const int odd = plain ? 0 : (sx & 1) * 2;
		uint16_t *d0 = s.px + (x0 + c0) * 240 + y0, *d1 = s.px + (x0 + c1) * 240 + y0;
		for (int y = 0; y < oh; y++) {
			const uint8_t *q = base + rows[y];
			int u = q[1], v = q[3];
			int r = 256 + t_rv[v], g = 256 + t_gu[u] + t_gv[v], b = 256 + t_bu[u];
			int l = q[odd];
			d0[y] = (uint16_t)((clip8[r + l] >> 3) << 11 | (clip8[g + l] >> 2) << 5 | clip8[b + l] >> 3);
			if (plain) {
				l = q[2];
				d1[y] = (uint16_t)((clip8[r + l] >> 3) << 11 | (clip8[g + l] >> 2) << 5 | clip8[b + l] >> 3);
			}
		}
	}
}
