// Chooses between the 3DS's own mic and the one on the audio jack.
//
// Normally the console picks by itself, and it ignores sources that do not look
// like a phone headset. The codec has an override for that choice (page 100,
// register 69: bit 7 = override on, bit 6 = external), as documented by libn3ds.
#pragma once
#include <3ds.h>

typedef enum { JACK_OFF, JACK_ON, JACK_FAILED } JackState;

// want = true: use the jack while something is plugged in. Call about once a
// second; it only writes when needed. want = false gives the choice back.
JackState jackmic_step(bool want);
void      jackmic_release(void);
Result    jackmic_error(void);
u8        jackmic_register(void);     // last value read, for the log
