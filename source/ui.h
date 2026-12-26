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
	int  red;                         // this many of the last lines are warnings
} UiState;

void   ui_set_backdrop(const uint16_t *px);     // 320 x 240, framebuffer layout
void   ui_draw_bottom(Surface s, const UiState *u);
void   ui_draw_top(Surface s, const UiState *u);
Button ui_hit(int x, int y);

// The list of mods
#define LIST_ROWS 8
typedef enum { K_HEAD, K_ONE, K_TICK, K_INFO } Kind;     // heading, one of several, any number, only to read
typedef struct { const char *name; Kind kind; bool on, warn; } UiRow;
typedef struct { UiRow row[LIST_ROWS]; int rows, chosen, top, total; const char *status, *save, *title; } UiList;
void ui_draw_list(Surface s, const UiList *l);
int  ui_hit_list(int x, int y);                 // 0.. = row, -1 = nothing, -2 = back, -3 = save
int  ui_wrap(const char *t, char out[][72], int max);     // breaks text to the width of the top screen

// The menu of games
#define GAMES 2
typedef struct { const char *name[GAMES], *about[GAMES]; int chosen; const char *version; } UiGames;
void ui_draw_games(Surface s, const UiGames *g);
int  ui_hit_games(int x, int y);                // -1 = nothing
