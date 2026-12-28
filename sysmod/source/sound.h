#pragma once
#include <3ds.h>
void sound_init(void);                  // makes the thread
void sound_on(bool on);
bool sound_ready(void);                 // enough for a message
u32  sound_pack(u8 *dst);               // McAudio and data; returns bytes, 0 = nothing
