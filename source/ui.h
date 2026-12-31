// Software-drawn interface. Works on any RGB565 buffer laid out like a 3DS
// framebuffer (columns first, bottom row first), so it can be tested on a PC.
#pragma once
#include <stdbool.h>
#include <stdint.h>

typedef struct { uint16_t off; uint8_t w; } Glyph;
typedef struct { const uint8_t *px; const Glyph *gl; int lo, hi, h, asc; } Font;
typedef struct { uint16_t *px; int w; } Surface;   // height is always 240

typedef enum {
	BTN_NONE, BTN_REC, BTN_GAIN_DOWN, BTN_GAIN_UP, BTN_AUTO, BTN_CAMERA, BTN_MODE, BTN_OUTSIDE, BTN_MIC,
	BTN_GALLERY, BTN_PHOTO, BTN_BACK, BTN_SWITCH, BTN_SOURCE, BTN_HOTKEY
} Button;

typedef struct {
	bool want_jack, jack_half, jack_on, jack_failed, mic_ok, recording, saving, autogain, front_camera;
	int  gain, peak, hold;
	bool clip;
	int  seconds;            // recording time
	int  minutes_left;       // on the SD card, -1 = unknown
	int  dropped_pct;        // repeated frames while recording
	const char *mode;        // "640x480"
	int  fps;
	const char *message;     // status or error line, may be NULL
	bool message_is_error;
	bool outside_page;       // the second page is open
	bool outside_on, outside_busy;
	const char *source, *hotkey;
	const char *version;     // "2.3.0"
} UiState;

void   ui_set_backdrop(const uint16_t *px);     // 320 x 240, framebuffer layout
void   ui_draw_bottom(Surface s, const UiState *u);
void   ui_draw_overlay(Surface s, const UiState *u);
Button ui_hit(int x, int y, bool outside_page);

// Draws a YUYV frame. Frames wider than the screen are halved (640 -> 320).
void   ui_draw_frame(Surface s, const uint8_t *yuyv, int w, int h, bool mirror);
void   ui_clear(Surface s, uint16_t colour);
void   ui_text_top(Surface s, int x, int y, const char *t);

// --------------------------------------------------------------- photo mode
#define UI_PHOTO_TILES 12
enum { PHOTO_NONE = -1, PHOTO_BACK = -2, PHOTO_SHOOT = -3 };            // or the number of a tile
typedef struct { const char *label, *value; bool changed; } PhotoTile;
typedef struct { PhotoTile tile[UI_PHOTO_TILES]; int sel; bool waiting; const char *message; bool message_is_error; } PhotoView;
void ui_draw_photo(Surface s, const PhotoView *v);
void ui_draw_count(Surface s, int seconds);     // self-timer, over the picture
int  ui_hit_photo(int x, int y);

// ------------------------------------------------------------------ gallery
#define UI_TILES   6
#define UI_THUMB_W 88
#define UI_THUMB_H 50

typedef struct { bool there; int kind; const char *label; const uint16_t *thumb; } Tile;   // kind: 0 video, 1 picture, 2 sound
typedef struct { Tile tile[UI_TILES]; int sel, tab, page, pages; const char *message; } GalleryView;
typedef struct { const char *name, *info, *message; bool moving, playing; double pos, len; } PlayerView;
typedef enum { GB_NONE, GB_BACK, GB_PREV, GB_NEXT, GB_PLAY, GB_BAR, GB_SEND, GB_TAB0 = 16, GB_TILE0 = 32 } GalleryButton;

typedef struct { const char *name, *status; bool ready; double part; } SendView;   // part: 0 .. 1, below 0 = no bar

void ui_draw_send(Surface s, const SendView *v);
bool ui_draw_qr(Surface s, const char *text);
void ui_draw_wait(Surface s, const char *t);
void ui_draw_gallery(Surface s, const GalleryView *v);
void ui_draw_player(Surface s, const PlayerView *v);
void ui_draw_caption(Surface s, const char *name, const char *info);    // over a picture on the top screen
void ui_draw_cover(Surface s, const char *name, const char *info);      // instead of a picture
GalleryButton ui_hit_gallery(int x, int y);
GalleryButton ui_hit_player(int x, int y);
double        ui_bar_at(int x);                                         // 0 .. 1
