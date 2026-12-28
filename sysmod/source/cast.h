// Takes pictures of the screens and codes what changed.
#pragma once
#include <3ds.h>
#include "proto.h"

typedef struct { const u8 *data; u16 len; u8 quality, state; } CastCell;       // state 2 and len > 0: to be sent
typedef struct { u32 frame, ms; u8 screen, half, n; CastCell c[MC_MAX_STRIPS]; } CastFrame;

void cast_init(void);                    // makes the threads
bool cast_start(void);                   // takes memory; false: not enough
void cast_stop(void);                    // gives it back
bool cast_on(void);
bool cast_wanted(void);                  // false: keep the memory free (an applet needs it, or the lid is closed)
void cast_options(const McOptions *o);
void cast_hold(int reason, int ms);      // ST_*: no pictures for now; ms > 0: for that long
void cast_all_again(void);               // a new viewer: send everything once
int  cast_state(void);                   // ST_*

CastFrame *cast_next(void);              // oldest finished picture or NULL
void cast_done(CastFrame *f);            // it has been sent
void cast_waiting(bool yes);             // the network keeps a finished picture waiting
void cast_stats(u16 fps10[2], u8 *encode_ms, u8 *quality);
