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
	BTN_BACK, BTN_SWITCH, BTN_SOURCE, BTN_HOTKEY
} Button;

typedef struct {
	bool want_jack, jack_always, jack_on, jack_failed, mic_ok, recording, saving, autogain, front_camera;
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
