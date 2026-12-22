// Everything that touches hardware or other processes. The test build replaces
// this file's functions with made-up screens, so the rest runs in an emulator.
#pragma once
#include <3ds.h>

typedef struct { u32 pa, fmt, stride, cols; } FbInfo;   // cols: 400, 800 or 320

extern bool hw_new3ds;

void hw_init(void);
FbInfo hw_fb(int screen);                               // 0 = top; pa = 0: not usable
// Copies the framebuffer. Refuses memory that is not plainly the screen's.
bool hw_fb_copy(int screen, const FbInfo *fb, u8 *dst, u32 size);
void hw_forget_app(void);
u64  hw_app_tid(void);                                  // running application, 0 = none
bool hw_module_present(u64 tid);
bool hw_extended_memory(void);                          // Old 3DS game in a big-memory mode
u32  hw_pad(void);                                      // KEY_* mask
Handle hw_steal(const char *service);
u32  hw_front_applet(void);

void mg_log(const char *fmt, ...);
