// Everything that touches hardware or other processes. The test build replaces
// this file's functions with made-up screens, so the rest runs in an emulator.
#pragma once
#include <3ds.h>

typedef struct { u32 pa, fmt, stride, cols; } FbInfo;   // cols: 400, 800 or 320

extern bool hw_new3ds;
void hw_init(void);
FbInfo hw_fb(int screen);                               // 0 = top; pa = 0: not usable
bool hw_fb_copy(const FbInfo *fb, u8 *dst, u32 size);   // refuses memory that is not plainly the screen's
void hw_forget_app(void);

typedef struct { u64 app; bool home, applet; } Running; // running application (0 = none), HOME Menu, another applet
Running hw_running(void);
bool hw_extended_memory(void);                          // Old 3DS game in a big-memory mode
bool hw_lid_open(void);
int  hw_battery(void);                                  // 0..5

bool hw_dsp_on(void);
void hw_dsp_read(int region, u32 *dst);                 // 160 stereo samples of what the speakers play

void *big_alloc(u32 size);                              // system memory; leaves room for the HOME Menu
void big_free_all(void);
void *soc_alloc(u32 size);                              // once, kept
void mc_log(const char *fmt, ...);
