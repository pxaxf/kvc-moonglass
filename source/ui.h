// Software-drawn interface, taken from KvC Moonglass. Works on any RGB565 buffer
// laid out like a 3DS framebuffer, so it can be looked at on a PC.
#pragma once
#include <stdbool.h>
#include <stdint.h>

typedef struct { uint16_t off; uint8_t w; } Glyph;
typedef struct { const uint8_t *px; const Glyph *gl; int lo, hi, h, asc; } Font;
typedef struct { uint16_t *px; int w; } Surface;   // height is always 240

typedef enum { M_IDLE, M_TODO, M_GOOD, M_BAD } Mark;
typedef enum { BTN_NONE, BTN_MAIN, BTN_PLUGINS, BTN_MODS, BTN_GET } Button;
#define ROWS 5
typedef struct {
	const char *version;
	struct { const char *name, *value; Mark mark; } row[ROWS];
	const char *main;                 // the big button
	const char *get;                  // the wide one below it
	const char *plugins, *mods;       // the two small ones, NULL = nothing to do
	int  progress;                    // 0..100 instead of the big button, -1 = none
	const char *head, *line[6];       // top screen
} UiState;

void   ui_set_backdrop(const uint16_t *px);     // 320 x 240, framebuffer layout
void   ui_draw_bottom(Surface s, const UiState *u);
void   ui_draw_top(Surface s, const UiState *u);
Button ui_hit(int x, int y);
