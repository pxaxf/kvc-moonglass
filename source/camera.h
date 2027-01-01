// Live camera frames in YUYV, delivered by a thread of its own.
#pragma once
#include <3ds.h>
#include "view.h"

typedef struct Frame Frame;
struct Frame {
	u8  *px;
	size_t (*encode)(Frame *f, u8 *dst, size_t cap);   // writes one JPEG, 0 = failed
	u64  tick;      // system tick when the frame arrived
	u32  seq;       // counts up, 0 = never used
	int  refs;
	int  w, h;
};

extern LightEvent camera_frame_event;    // one-shot, set for every new frame

bool   camera_setup(void);               // allocates buffers, once
void   camera_teardown(void);
void   camera_view(const View *v);        // what the next start records of its pictures; NULL = all
bool   camera_start(bool front, int w, int h, int fps);
void   camera_stop(void);
Result camera_error(void);
u8    *camera_buffer(int i);              // 0 .. 3: room for 640x480, free while the camera is stopped

// Returns the newest frame if it is newer than last_seq, else NULL.
Frame *camera_acquire(u32 last_seq);
void   camera_release(Frame *f);
