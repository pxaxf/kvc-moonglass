// Everything the parts of the game share.
#pragma once
#include "game.h"
#include "track.h"
#include "memes.h"
enum { UP_BLADE, UP_HP, UP_ENGINE, UP_TIRES, UP_BATTERY, UP_N };
enum { ST_WALLS, ST_CUTS, ST_PARRY, ST_PERFECT, ST_LIKES, ST_YEET, ST_WINS, ST_DEATHS, ST_N };
typedef struct { uint32_t magic; int size; int chapter; int aura; uint8_t up[8]; uint8_t rank[2][8]; float best[8]; uint8_t meme[32]; int stat[12]; uint32_t ach; uint8_t chaos, shake, assist, depth; uint8_t mus, sfx, pad[2]; } Save;
extern Save g_sv;
extern int g_ch;                    // current chapter 0..4
extern float g_energy;              // 0..100, blade energy and nitro
extern float g_time;                // seconds since start
extern bool g_story;                // story run (race then boss) or a single race/boss
void save_now(void);
void add_energy(float e);
int  meme_count(void);
bool meme_get(int id);              // collects; true when new
void ach(int id);

// ui.c
enum { P_WHITE, P_PINK, P_CYAN, P_GOLD, P_RED };
void pop(const char *t, int style, float big);              // shouted word on the top screen
void pop_meme(int id);                                      // picture slams into view
void random_meme(float chance);                             // out of context, respects the meme level
void ui_reset(void); void ui_step(void); void ui_draw_pops(void);
void feed_step(bool active); void feed_draw(float x, float w);     // doomscrolling on the lower screen
void bar(int s,float x,float y,float w,float h,float v,col a,col b);
void panel(int s,float x,float y,float w,float h,col rim);
void key_hint(int s,float x,float y,const char *k,const char *t);
void shake(float a); extern float g_shake, g_popscale, g_popy; extern float g_flash; extern col g_flashc;
extern const col PC[5];
#define C_PINK HEX(0xFF2888)
#define C_CYAN HEX(0x28E6FF)
#define C_GOLD HEX(0xFFD23C)
#define C_RED  HEX(0xFF3040)
#define C_DIM  HEX(0x8a86b0)

// modes: step returns nonzero when finished
enum { R_RUN, R_WON, R_LOST, R_QUIT };
void race_start(int city); int race_step(void); void race_draw(void);
void fight_start(int boss); int fight_step(void); void fight_draw(void); int fight_blade(void); void fight_showcase(int boss,float t);
typedef struct { int score, drift, walls, place, likes; float time; char rank; bool win; } Result;
extern Result g_res;
void car_draw(const Fr *m, int style, float steer, float wheel, float brake, float slashT);
extern const char *const BOSS[CITIES]; extern const char *const BOSS_SUB[CITIES];
