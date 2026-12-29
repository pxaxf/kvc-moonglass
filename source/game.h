#pragma once
#include "plat.h"
#include "audio.h"
void game_init(void);
void game_step(void);      // one 1/60 s tick
void game_draw(void);      // records both screens
void game_leave(void);      // last save before the program ends
void boot_draw(float p);   // progress picture, needs only the UI sheet
float plat_depth(void);    // the player's 3D strength setting
extern bool g_quit; extern bool g_demo;       // demo: the game plays itself (tests)
extern int g_detail;       // 0..2, lowered automatically when the console cannot keep up
