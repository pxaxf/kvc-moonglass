#include "ui.h"
#include "font_data.h"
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

typedef struct { int x, y, w, h; } Rect;
static const Rect R_LIST    = {  10,  28, 300, 112 };
static const Rect R_MAIN    = {  10, 146, 300,  36 };
static const Rect R_GET     = {  10, 187, 300,  24 };
static const Rect R_PLUGINS = {  10, 214, 146,  23 };
static const Rect R_MODS    = { 164, 214, 146,  23 };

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

static void line(Surface s, float x0, float y0, float x1, float y1, float w, uint16_t c)
{
	float dx = x1 - x0, dy = y1 - y0, l2 = dx * dx + dy * dy;
	for (int y = (int)(fminf(y0, y1) - w - 1); y <= (int)(fmaxf(y0, y1) + w + 1); y++)
		for (int x = (int)(fminf(x0, x1) - w - 1); x <= (int)(fmaxf(x0, x1) + w + 1); x++) {
			float t = ((x - x0) * dx + (y - y0) * dy) / l2;
			t = t < 0 ? 0 : t > 1 ? 1 : t;
			float ex = x - x0 - t * dx, ey = y - y0 - t * dy, d = w / 2 + .5f - sqrtf(ex * ex + ey * ey);
			if (d > 0) blend(s, x, y, c, d >= 1 ? 32 : (int)(d * 32));
		}
}
static void tick(Surface s, float cx, float cy, float r, uint16_t c)
{
	float w = r * .34f < 1.8f ? 1.8f : r * .34f;
	line(s, cx - r * .75f, cy + r * .05f, cx - r * .2f, cy + r * .6f, w, c);
	line(s, cx - r * .2f, cy + r * .6f, cx + r * .8f, cy - r * .6f, w, c);
}

// The logo: a crescent holding a tick.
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
	tick(s, cx + r * .34f, cy - r * .10f, r * .62f, c);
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

static void mark(Surface s, int x, int y, Mark m)
{
	if (m == M_IDLE) { disc(s, x, y, 4, RGB(150, 182, 208)); return; }
	disc(s, x, y, 7, m == M_BAD ? C_RED : m == M_TODO ? C_WHITE : C_DEEP);
	if (m == M_TODO) disc(s, x, y, 4, C_ICE);
	if (m == M_GOOD) tick(s, x, y, 5, C_WHITE);
	if (m == M_BAD) { fill(s, x - 1, y - 4, 2, 5, C_WHITE); fill(s, x - 1, y + 3, 2, 2, C_WHITE); }
}

static void small_button(Surface s, Rect r, const char *t)
{
	if (!t) return;
	PANE(r);
	centred(s, &font_small, r, t, C_TEXT);
}

void ui_draw_bottom(Surface s, const UiState *u)
{
	if (backdrop) memcpy(s.px, backdrop, 320 * 240 * 2); else ui_clear(s, RGB(190, 216, 236));
	logo(s, 20, 14, 9, C_DEEP);
	text(s, &font_mid, 36, 14 - font_mid.h / 2, "KvC Moonfix", C_TEXT);
	right(s, &font_small, 306, 14 - font_small.h / 2, u->version, C_TEXT);
	PANE(R_LIST);
	for (int i = 0; i < ROWS; i++) {
		int y = R_LIST.y + 6 + i * 20;
		if (!u->row[i].name) continue;
		mark(s, 25, y + 10, u->row[i].mark);
		text(s, &font_small, 40, y + 1, u->row[i].name, C_TEXT);
		right(s, &font_small, 300, y + 1, u->row[i].value, u->row[i].mark == M_BAD ? C_WINE : u->row[i].mark == M_IDLE ? C_DIM : C_TEXT);
	}
	if (u->progress >= 0) {
		PANE(R_MAIN);
		fill(s, 30, R_MAIN.y + 24, 260, 6, RGB(176, 200, 220));
		fill(s, 30, R_MAIN.y + 24, 260 * u->progress / 100, 6, C_DEEP);
		centred(s, &font_small, (Rect){ 10, R_MAIN.y + 2, 300, 20 }, u->main, C_TEXT);
	} else {
		glass(s, R_MAIN, 14, C_DEEP, 26, 32);
		centred(s, &font_mid, R_MAIN, u->main, C_WHITE);
		small_button(s, R_GET, u->get);
		small_button(s, R_PLUGINS, u->plugins);
		small_button(s, R_MODS, u->mods);
	}
}

void ui_draw_top(Surface s, const UiState *u)
{
	if (backdrop) {                                  // the same sky, continued to the left
		for (int x = 0; x < 80; x++) memcpy(at(s, x, 239), backdrop + (x & 3) * 240, 480);
		memcpy(at(s, 80, 239), backdrop, 320 * 240 * 2);
	} else ui_clear(s, RGB(190, 216, 236));
	Rect r = { 24, 26, 352, 188 };
	PANE(r);
	logo(s, 56, 58, 18, C_DEEP);
	text(s, &font_mid, 86, 46, u->head, C_TEXT);
	for (int i = 0; i < 6; i++) if (u->line[i]) text(s, &font_small, 42, 90 + i * 19, u->line[i], i >= 6 - u->red ? C_WINE : C_TEXT);
}

static bool in(Rect r, int x, int y) { return x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h; }
Button ui_hit(int x, int y) { return in(R_MAIN, x, y) ? BTN_MAIN : in(R_GET, x, y) ? BTN_GET : in(R_PLUGINS, x, y) ? BTN_PLUGINS : in(R_MODS, x, y) ? BTN_MODS : BTN_NONE; }

static const Rect R_MODLIST = {  10,  28, 300, 172 };
static const Rect R_BACK    = {  10, 206,  92,  28 };
static const Rect R_SAVE    = { 110, 206, 200,  28 };

void ui_draw_list(Surface s, const UiList *l)
{
	if (backdrop) memcpy(s.px, backdrop, 320 * 240 * 2); else ui_clear(s, RGB(190, 216, 236));
	logo(s, 20, 14, 9, C_DEEP);
	text(s, &font_mid, 36, 14 - font_mid.h / 2, l->title ? l->title : "Mods and plugins", C_TEXT);
	right(s, &font_small, 306, 14 - font_small.h / 2, l->status, C_TEXT);
	PANE(R_MODLIST);
	for (int i = 0; i < l->rows; i++) {
		const UiRow *r = &l->row[i];
		int y = R_MODLIST.y + 6 + i * 20;
		if (r->kind == K_HEAD) { text(s, &font_small, 18, y + 1, r->name, C_DEEP); continue; }
		if (i == l->chosen) glass(s, (Rect){ 14, y, 284, 20 }, 8, C_ICE, 14, 18);
		if (r->kind == K_ONE)  { disc(s, 27, y + 10, 7, C_DEEP); disc(s, 27, y + 10, 5.5f, C_WHITE); if (r->on) disc(s, 27, y + 10, 3.5f, C_DEEP); }
		if (r->kind == K_TICK) { fill(s, 20, y + 3, 14, 14, C_DEEP); if (!r->on) fill(s, 21, y + 4, 12, 12, C_WHITE); else tick(s, 27, y + 10, 5, C_WHITE); }
		if (r->kind == K_INFO) disc(s, 27, y + 10, 3, C_DIM);
		text(s, &font_small, 42, y + 1, r->name, C_TEXT);
		if (r->warn) mark(s, 284, y + 10, M_BAD);
	}
	if (l->total > LIST_ROWS) {
		int h = 156 * LIST_ROWS / l->total;
		fill(s, 303, R_MODLIST.y + 8, 3, 156, RGB(176, 200, 220));
		fill(s, 303, R_MODLIST.y + 8 + (156 - h) * l->top / (l->total - LIST_ROWS), 3, h, C_DEEP);
	}
	small_button(s, R_BACK, "B  Back");
	if (!*l->save) return;
	glass(s, R_SAVE, 12, C_DEEP, 26, 32);
	centred(s, &font_small, R_SAVE, l->save, C_WHITE);
}

int ui_hit_list(int x, int y)
{
	if (in(R_BACK, x, y)) return -2;
	if (in(R_SAVE, x, y)) return -3;
	if (!in(R_MODLIST, x, y) || y < R_MODLIST.y + 6) return -1;
	int i = (y - R_MODLIST.y - 6) / 20;
	return i < LIST_ROWS ? i : -1;
}

int ui_wrap(const char *t, char out[][72], int max)
{
	int n = 0;
	while (*t && n < max) {
		int best = 0, len = 0;
		char *o = out[n];
		while (t[len] && t[len] != '\n' && len < 71) {
			o[len] = t[len]; o[len + 1] = 0; len++;
			if (text_w(&font_small, o) > 318) { len--; break; }
			if (t[len] == ' ' || !t[len] || t[len] == '\n') best = len;
		}
		if (!best) best = len ? len : 1;
		memcpy(o, t, best); o[best] = 0;
		t += best;
		while (*t == ' ' || *t == '\n') t++;
		n++;
	}
	return n;
}

static Rect game_rect(int i) { return (Rect){ 10, 34 + i * 84, 300, 74 }; }

void ui_draw_games(Surface s, const UiGames *g)
{
	if (backdrop) memcpy(s.px, backdrop, 320 * 240 * 2); else ui_clear(s, RGB(190, 216, 236));
	logo(s, 20, 14, 9, C_DEEP);
	text(s, &font_mid, 36, 14 - font_mid.h / 2, "KvC Moonfix", C_TEXT);
	right(s, &font_small, 306, 14 - font_small.h / 2, g->version, C_TEXT);
	for (int i = 0; i < GAMES; i++) {
		Rect r = game_rect(i);
		bool on = i == g->chosen;
		if (on) glass(s, r, 14, C_DEEP, 26, 32); else PANE(r);
		uint16_t ink = on ? C_WHITE : C_DEEP;
		if (!i) logo(s, 44, r.y + 37, 18, ink);
		else { disc(s, 44, r.y + 37, 18, ink); disc(s, 44, r.y + 37, 14, on ? C_DEEP : C_WHITE); disc(s, 44, r.y + 37, 9, RGB(232, 178, 60)); }
		text(s, &font_mid, 80, r.y + 14, g->name[i], on ? C_WHITE : C_TEXT);
		text(s, &font_small, 80, r.y + 40, g->about[i], on ? C_WHITE : C_TEXT);
	}
	centred(s, &font_small, (Rect){ 10, 206, 300, 28 }, "A: open     START: exit", C_TEXT);
}
int ui_hit_games(int x, int y) { for (int i = 0; i < GAMES; i++) if (in(game_rect(i), x, y)) return i; return -1; }
