// The console's screens as a frame source, with the camera's interface.
#pragma once
#include "camera.h"
bool screens_setup(bool both);
bool screens_start(bool both, int fps);
void screens_stop(void);
void screens_hold(int ms);        // no reading for a while (a program is starting)
Frame *screens_acquire(u32 last_seq);
void   screens_release(Frame *f);
