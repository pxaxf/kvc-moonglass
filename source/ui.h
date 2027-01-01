// Software-drawn interface. Works on any RGB565 buffer laid out like a 3DS
// framebuffer (columns first, bottom row first), so it can be tested on a PC.
#pragma once
#include <stdbool.h>
#include <stdint.h>

typedef struct { uint16_t off; uint8_t w; } Glyph;
typedef struct { const uint8_t *px; const Glyph *gl; int lo, hi, h, asc; } Font;
// w is the width of the real screen, its height is always 240. turned: how the console is held,
// 0 = normally, 1 = top screen on the left, 2 = top screen on the right. Coordinates are always
// those of the person looking at it: a turned bottom screen is 240 wide and 320 high.
typedef struct { uint16_t *px; int w; int turned; } Surface;
void     ui_point(int turned, int *x, int *y);      // touch screen -> what the person sees
uint32_t ui_dpad(int turned, uint32_t keys);        // the same for the D-pad (KEY_DUP and so on)
void     ui_press(int x, int y);                    // lights up what is under the finger; -1 = no finger

// ------------------------------------------------------- the bar on all pages
typedef enum { TAB_GALLERY, TAB_VIDEO, TAB_PHOTO, TAB_OUTSIDE, TAB_COUNT } Tab;
int ui_hit_tab(int x, int y, int turned);           // a Tab, or -1

typedef enum { SHAPE_WIDE, SHAPE_TALL, SHAPE_LEFT, SHAPE_RIGHT, SHAPE_COUNT } Shape;     // the last two: 9:16, console turned
static inline int shape_turned(int shape) { return shape == SHAPE_LEFT ? 1 : shape == SHAPE_RIGHT ? 2 : 0; }

typedef enum {
	BTN_NONE, BTN_REC, BTN_GAIN_DOWN, BTN_GAIN_UP, BTN_AUTO, BTN_CAMERA, BTN_SHAPE, BTN_MODE, BTN_MIC,
	BTN_SWITCH, BTN_SOURCE, BTN_HOTKEY
} Button;

typedef struct {
	bool want_jack, jack_half, jack_on, jack_failed, mic_ok, recording, saving, autogain, front_camera;
	int  gain, peak, hold;
	bool clip;
	int  seconds;            // recording time
	int  minutes_left;       // on the SD card, -1 = unknown
	int  dropped_pct;        // repeated frames while recording
	const char *mode;        // "640x480"
	int  fps, shape;
	const char *message;     // status or error line, may be NULL
	bool message_is_error;
	bool outside_page;       // the page for recording outside the app is open
	bool outside_on, outside_busy;
	const char *source, *hotkey;
	const char *version;     // "2.3.0"
} UiState;

void   ui_set_backdrop(const uint16_t *px);     // 320 x 240, framebuffer layout
void   ui_draw_bottom(Surface s, const UiState *u);
void   ui_draw_overlay(Surface s, const UiState *u);
Button ui_hit(int x, int y, int turned, bool outside_page);

// Draws a part of a YUYV picture (w x h) as large as fits in the middle of the
// top screen. The camera turns with the console, so this is never turned, and the
// selfie camera already delivers a mirror image, so this does not mirror it either.
typedef struct { int x, y, w, h; } Part;
void   ui_draw_frame(Surface s, const uint8_t *yuyv, int w, int h, Part p);
void   ui_clear(Surface s, uint16_t colour);
void   ui_text_top(Surface s, int x, int y, const char *t);

// --------------------------------------------------------------- photo mode
#define UI_PHOTO_TILES 12                       // on the page with the picture settings
enum { PHOTO_NONE, PHOTO_SHOOT, PHOTO_CAMERA, PHOTO_SHAPE, PHOTO_TIMER, PHOTO_SETTINGS, PHOTO_LESS = 32, PHOTO_MORE = 64 };   // + number of the tile
typedef struct { const char *label, *value; bool changed; } PhotoTile;    // value NULL = a button
typedef struct {
	bool settings;                              // that page instead of the first one
	const char *camera, *shape, *shape_label, *timer, *size;
	int  shape_kind, changed;                   // number of settings that are not normal
	PhotoTile tile[UI_PHOTO_TILES]; int sel;
	bool waiting; const char *message; bool message_is_error;
} PhotoView;
void ui_draw_photo(Surface s, const PhotoView *v);
void ui_draw_count(Surface s, int seconds);     // self-timer, over the picture
int  ui_hit_photo(int x, int y, int turned, bool settings);

// ------------------------------------------------------------------ gallery
#define UI_TILES   6
#define UI_THUMB_W 88
#define UI_THUMB_H 50

typedef struct { bool there; int kind; const char *label; const uint16_t *thumb; } Tile;   // kind: 0 video, 1 picture, 2 sound
typedef struct { Tile tile[UI_TILES]; int sel, tab, page, pages; const char *message; } GalleryView;
typedef struct { const char *name, *info, *message; bool moving, playing, tall, turned, message_is_error; double pos, len; } PlayerView;   // tall: can be turned
typedef enum { GB_NONE, GB_BACK, GB_PREV, GB_NEXT, GB_PLAY, GB_BAR, GB_SEND, GB_TURN, GB_TAB0 = 16, GB_TILE0 = 32 } GalleryButton;

typedef struct { const char *name, *status; bool ready; double part; } SendView;   // part: 0 .. 1, below 0 = no bar

void ui_draw_send(Surface s, const SendView *v);
bool ui_draw_qr(Surface s, const char *text);
void ui_draw_wait(Surface s, const char *t);
void ui_draw_gallery(Surface s, const GalleryView *v);
void ui_draw_player(Surface s, const PlayerView *v);
void ui_draw_caption(Surface s, const char *name, const char *info);    // over a picture on the top screen
void ui_draw_cover(Surface s, const char *name, const char *info);      // instead of a picture
GalleryButton ui_hit_gallery(int x, int y);
GalleryButton ui_hit_player(int x, int y, bool tall);
double        ui_bar_at(int x);                                         // 0 .. 1
