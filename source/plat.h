// What the game needs from the machine it runs on.
#pragma once
#include "gfx.h"
enum { K_A=1,K_B=2,K_X=4,K_Y=8,K_L=16,K_R=32,K_UP=64,K_DOWN=128,K_LEFT=256,K_RIGHT=512,K_START=1024,K_SELECT=2048,K_TOUCH=4096 };
typedef struct { uint32_t held,down,up; float x,y; float tx,ty; float slider; } Input;
extern Input in;
void *plat_alloc(size_t n);          // memory the GPU can read
void  plat_free(void *p);
void *plat_load(const char *name,int *size);   // romfs file, malloc'd
FILE *plat_open(const char *name);
void  plat_flush(void *p,size_t n);
const char *plat_music(void);        // folder with the player's songs
void  plat_save(const void *d,int n);   // copies and returns at once, a worker writes it
void  plat_save_wait(void);
 int plat_loadsave(void *d,int n);
