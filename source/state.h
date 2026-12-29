// Everything the parts of the game share.
#pragma once
#include "game.h"
#include "track.h"
#include "memes.h"
enum { UP_BLADE, UP_HP, UP_ENGINE, UP_TIRES, UP_BATTERY, UP_N };
enum { ST_WALLS, ST_CUTS, ST_PARRY, ST_PERFECT, ST_LIKES, ST_YEET, ST_WINS, ST_DEATHS, ST_LAGHITS, ST_N };
#define SNAPMAX 3000
typedef struct { uint32_t magic; int size; int chapter; int aura; uint8_t up[8]; uint8_t rank[2][8]; float best[8]; uint8_t meme[32]; int stat[12]; uint32_t ach; uint8_t chaos, shake, assist, depth; uint8_t mus, sfx, pad[2];      // up to here: version 1.0
	uint8_t meme2[32]; float hour, scrolled; short pc, opc; int8_t var[3], ovar[3]; uint8_t flag, oflag, started, finished, bg, city; short pic; uint16_t ends; uint8_t radio, hints; short spare[8];
	uint8_t snapkind, snapcity, snapstory, snapver; int snapn; uint8_t snap[SNAPMAX]; } Save;           // snap: the race (1) or fight (2) that was running
#define SAVE_OLD ((int)offsetof(Save,meme2))
extern Save g_sv;
extern int g_ch;                    // current chapter 0..4
extern float g_energy;              // 0..100, blade energy and nitro
extern float g_time;                // seconds since start
extern bool g_story;                // story run (race then boss) or a single race/boss
void save_now(void);
void add_energy(float e);
int  meme_count(void);
bool meme_has(int id);
bool meme_get(int id);              // collects; true when new
void ach(int id);
void take_likes(int n);

// ---- ui.c
enum { P_WHITE, P_PINK, P_CYAN, P_GOLD, P_RED };
void pop(const char *t, int style, float big);              // shouted word on the top screen
void pop_meme(int id);                                      // picture slams into view
void random_meme(float chance);                             // out of context, respects the meme level
void ui_reset(void); void ui_step(void); void ui_draw_pops(void);
enum { W_KAI, W_GRANDMA, W_CRASHOUT, W_LATENCY, W_DJ, W_CEO, W_ALGO, W_PIGEON, W_MOTH, W_VIVI, W_N };
enum { MO_FLAT, MO_SMUG, MO_SHOUT, MO_SHOCK, MO_CRAZY, MO_CRY, MO_LAUGH, MO_SMILE, MO_DEAD };
extern const char *const NAME[W_N]; extern const col NCOL[W_N];
void cast_img(int s,int who,int mood,float x,float y,float h,col k,bool flip);     // whole sprite, h pixels tall
void cast_face(int s,int who,int mood,float x,float y,float sz);                   // square crop of the head
void chat(int who,int mood,const char *t);                  // radio message while playing
bool chat_busy(void);
void icon(int s,int i,float x,float y,float sz,col k);      // enum below
enum { IC_PING, IC_BURST, IC_ROLL, IC_FREEZE, IC_HEART, IC_PLAY, IC_NEXT, IC_CAR };
// touch: g_tap is true for one step when the pen left the screen without dragging
extern bool g_tap; extern float g_tapx, g_tapy;
bool tapped(float x,float y,float w,float h);
bool held_in(float x,float y,float w,float h);
void button(float x,float y,float w,float h,const char *t,const char *sub,bool on,col k);     // lower screen
typedef struct { float x,y,w,h,dx,dy; int cols; } Grid;
int  grid_step(const Grid *g,int n,int *sel);               // D-pad, stick, A and touch; returns the chosen item or -1
#define GX(g,i) ((g)->x+((i)%(g)->cols)*(g)->dx)
#define GY(g,i) ((g)->y+((i)/(g)->cols)*(g)->dy)
void bottom_bg(const char *t,col k);
void lag_button(float x,float y,int icon,const char *dir,int cost,bool active);
enum { FEED_OFF, FEED_GAME, FEED_PHONE };
void feed_step(int mode); void feed_draw(float x,float w);     // doomscrolling on the lower screen
void feed_top(void);                                        // phone app: the post in the middle, big, on the top screen
void bar(int s,float x,float y,float w,float h,float v,col a,col b);
void panel(int s,float x,float y,float w,float h,col rim);
float key_hint(int s,float x,float y,const char *k,const char *t);     // returns the width
void clock_str(char *b);
void shake(float a); extern float g_shake, g_popscale, g_popy; extern float g_flash; extern col g_flashc;
extern const col PC[5];
#define C_PINK HEX(0xFF2888)
#define C_CYAN HEX(0x28E6FF)
#define C_GOLD HEX(0xFFD23C)
#define C_RED  HEX(0xFF3040)
#define C_DIM  HEX(0x9a96c0)

// ---- story.c
enum { SR_RUN, SR_RACE, SR_FIGHT, SR_FIN, SR_MENU };
void story_new(int chapter);                                // starts from the beginning of a chapter
void story_enter(void);                                     // (re)builds the scene for the saved position
int  story_step(void); void story_draw(void);
void story_won(void);                                       // the race or fight the story asked for is done
int  story_at(void);                                        // SR_RACE / SR_FIGHT when the saved position is one, else SR_RUN
int  ends_found(void); void endings_draw_top(int sel); int endings_n(void); const char *ending_name(int i);

// ---- modes: step returns nonzero when finished
enum { R_RUN, R_WON, R_LOST, R_QUIT };
void race_start(int city); int race_step(void); void race_draw(void); int race_save(void *d); bool race_load(const void *d,int n);
void fight_start(int boss); int fight_step(void); void fight_draw(void); int fight_blade(void); void fight_showcase(int boss,float t); int fight_save(void *d); bool fight_load(const void *d,int n);
typedef struct { int score, drift, walls, place, likes; float time; char rank; bool win; } Result;
extern Result g_res;
void car_draw(const Fr *m, int style, float steer, float wheel, float brake, float slashT);
extern const char *const BOSS[CITIES]; extern const char *const BOSS_SUB[CITIES];
