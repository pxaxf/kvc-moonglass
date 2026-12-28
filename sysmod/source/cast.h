// Takes pictures of the screens and codes what changed.
#pragma once
#include <3ds.h>
#include "proto.h"

void cast_init(void);                    // makes the threads
bool cast_start(void);                   // takes memory; false: not enough
void cast_stop(void);                    // gives it back
bool cast_on(void);
bool cast_wanted(void);                  // false: keep the memory free (an applet needs it, or the lid is closed)
void cast_options(const McOptions *o);
void cast_hold(int reason, int ms);      // ST_*: no pictures for now; ms > 0: for that long
void cast_all_again(void);               // a new viewer: send everything once
int  cast_state(void);                   // ST_*

// For the network thread. A picture can be taken piece by piece while it is still being coded.
extern LightEvent cast_news;             // something new to take
u32  cast_take(u8 *out, u32 cap, int *kind);       // body of an MP_VIDEO or MP_END packet; 0: nothing right now
u32  cast_sync(int screen, u8 *out);     // the last MP_END once more; 0: there was none
void cast_rate(u32 bytes_per_second);    // what pictures may use
void cast_damaged(int screen, u32 strips, u32 frame);        // these did not arrive, as of that picture
void cast_stats(McStatus *s);
