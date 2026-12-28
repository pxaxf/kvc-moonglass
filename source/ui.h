// Software-drawn interface. Works on any RGB565 buffer laid out like a 3DS
// framebuffer (columns first, bottom row first), so it can be tested on a PC.
#pragma once
#include <stdbool.h>
#include <stdint.h>

typedef struct { uint16_t off; uint8_t w; } Glyph;
typedef struct { const uint8_t *px; const Glyph *gl; int lo, hi, h, asc; } Font;
typedef struct { uint16_t *px; int w; } Surface;   // height is always 240
typedef enum { BTN_NONE, BTN_SWITCH, BTN_NEW, BTN_LIGHT } Button;
typedef struct { bool on, busy, watched, light, setup, restarting, connecting; int code; const char *ip, *message, *version; } UiState;

void ui_set_backdrop(const uint16_t *px);          // 320 x 240
void ui_clear(Surface s, uint16_t c);
void ui_draw_top(Surface s, const UiState *u);
void ui_draw_bottom(Surface s, const UiState *u);
Button ui_hit(int x, int y);
