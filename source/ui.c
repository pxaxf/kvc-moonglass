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
#define C_WINE   RGB(120,  14,  30)
#define C_SHADE  RGB( 60, 106, 146)
#define C_BLACK  0

typedef struct { int x, y, w, h; } Rect;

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

// The logo: a crescent, and waves going out from it.
static void logo(Surface s, float cx, float cy, float r, uint16_t c)
{
	for (int y = (int)(cy - r - 1); y <= (int)(cy + r + 1); y++)
		for (int x = (int)(cx - r - 1); x <= (int)(cx + r + 1); x++) {
			float dx = x - cx, dy = y - cy, ex = dx - r * .40f, d = r + .5f - sqrtf(dx * dx + dy * dy), e = sqrtf(ex * ex + dy * dy) - r * .80f + .5f;
			d = d > 1 ? 1 : d;
			e = e > 1 ? 1 : e;
			float a = d > 0 && e > 0 ? d * e : 0, wx = dx - r * .10f, q = sqrtf(wx * wx + dy * dy);
			float w = r * .115f + .5f - q;                          // the source, then two waves
			for (int i = 0; i < 2 && wx > 0 && fabsf(dy) < wx * .95f; i++) { float k = r * .06f + .5f - fabsf(q - r * (.40f + i * .30f)); if (k > w) w = k; }
			w = w > 1 ? 1 : w;
			if (w > a) a = w;
			if (a > 0) blend(s, x, y, c, (int)(a * 32));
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

static void title(Surface s, const char *t, const char *r)
{
	logo(s, 20, 14, 9, C_DEEP);
	text(s, &font_mid, 36, 14 - font_mid.h / 2, t, C_TEXT);
	right(s, &font_small, 306, 14 - font_small.h / 2, r, C_TEXT);
}


static const Rect R_SWITCH = {  10,  30, 300, 54 };
static const Rect R_CODE   = {  10,  92, 146, 84 };
static const Rect R_INFO   = { 164,  92, 146, 84 };
static const Rect R_NEW    = {  10, 184, 146, 28 };
static const Rect R_LIGHT  = { 164, 184, 146, 28 };

void ui_draw_bottom(Surface s, const UiState *u)
{
	char t[48];
	if (backdrop) memcpy(s.px, backdrop, 320 * 240 * 2); else ui_clear(s, RGB(190, 216, 236));
	title(s, "KvC Mooncast", u->version);

	if (u->on) glass(s, R_SWITCH, 14, C_ICE, 30, 22); else glass(s, R_SWITCH, 14, C_WHITE, 24, 15);
	knob(s, R_SWITCH.x + 27, R_SWITCH.y + 27, 14, u->on);
	const char *big = u->on ? "A  Turn off" : "A  Turn on", *small = u->on ? "Ready in games and the HOME Menu" : "Stays on until the console is turned off";
	if (u->setup) { big = "A  Switch on in Luma3DS"; small = "Changes one option, then restarts the 3DS"; }
	if (u->busy) big = "One moment...";
	if (u->restarting) { big = "Restarting..."; small = "Then open KvC Mooncast again"; }
	text(s, &font_mid, 62, 35, big, C_TEXT);
	text(s, &font_small, 62, 57, small, C_TEXT);

	PANE(R_CODE);
	centred(s, &font_small, (Rect){ R_CODE.x, R_CODE.y + 7, R_CODE.w, 18 }, "Code for the PC", C_DIM);
	if (u->watched) snprintf(t, sizeof t, "Hidden"); else snprintf(t, sizeof t, "%d %d %d %d", u->code / 1000, u->code / 100 % 10, u->code / 10 % 10, u->code % 10);
	centred(s, u->watched ? &font_mid : &font_big, (Rect){ R_CODE.x, R_CODE.y + 26, R_CODE.w, 34 }, t, u->watched ? C_DIM : C_TEXT);
	centred(s, &font_small, (Rect){ R_CODE.x, R_CODE.y + 61, R_CODE.w, 18 }, u->watched ? "" : "Needed once", C_DIM);

	PANE(R_INFO);
	centred(s, &font_small, (Rect){ R_INFO.x, R_INFO.y + 7, R_INFO.w, 18 }, "IP address", C_DIM);
	centred(s, &font_mid, (Rect){ R_INFO.x, R_INFO.y + 30, R_INFO.w, 24 }, u->watched ? "Hidden" : u->ip ? u->ip : u->connecting ? "Connecting..." : "No Wi-Fi", u->watched ? C_DIM : u->ip || u->connecting ? C_TEXT : C_WINE);
	centred(s, &font_small, (Rect){ R_INFO.x, R_INFO.y + 61, R_INFO.w, 18 }, u->watched ? "" : "If the PC cannot find it", C_DIM);

	PANE(R_NEW);   centred(s, &font_small, R_NEW, "Y  New code", C_TEXT);
	PANE(R_LIGHT); centred(s, &font_small, R_LIGHT, u->light ? "X  Light: on" : "X  Light: off", C_TEXT);

	if (u->message) text(s, &font_small, 14, 219, u->message, C_WINE);
	else { text(s, &font_small, 14, 219, u->watched ? "The PC is watching" : u->on ? "Waiting for the PC" : u->setup ? "Needed once for streaming" : "", C_TEXT); right(s, &font_small, 306, 219, "START  Exit", C_TEXT); }
}

void ui_draw_top(Surface s, const UiState *u)
{
	static const char *const step[3] = { "Start KvC Mooncast on the PC", "The first time, type in the code below", "Press START here and play any game" };
	for (int x = 0; x < s.w; x++) {                       // the backdrop is 80 columns narrower
		const uint16_t *b = backdrop ? backdrop + (x < 40 ? 0 : x >= s.w - 40 ? 319 : x - 40) * 240 : NULL;
		if (b) memcpy(s.px + x * 240, b, 480); else fill(s, x, 0, 1, 240, RGB(190, 216, 236));
	}
	logo(s, 82, 50, 26, C_DEEP);
	text(s, &font_big, 122, 18, "KvC Mooncast", C_TEXT);
	char t[40];
	if (u->watched) snprintf(t, sizeof t, "Connected to the PC");
	else snprintf(t, sizeof t, "IP address:  %s", u->ip ? u->ip : u->connecting ? "connecting..." : "no Wi-Fi");
	text(s, &font_mid, 124, 57, t, u->watched || u->ip || u->connecting ? C_TEXT : C_WINE);
	glass(s, (Rect){ 24, 98, 352, 116 }, 14, C_WHITE, 20, 12);
	for (int i = 0; i < 3; i++) {
		char n[2] = { (char)('1' + i), 0 };
		disc(s, 50, 124 + i * 32, 11, C_DEEP);
		centred(s, &font_small, (Rect){ 39, 113 + i * 32, 22, 22 }, n, C_WHITE);
		text(s, &font_mid, 74, 124 + i * 32 - font_mid.h / 2, step[i], C_TEXT);
	}
}

static bool in(Rect r, int x, int y) { return x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h; }
Button ui_hit(int x, int y) { return in(R_SWITCH, x, y) ? BTN_SWITCH : in(R_NEW, x, y) ? BTN_NEW : in(R_LIGHT, x, y) ? BTN_LIGHT : BTN_NONE; }
