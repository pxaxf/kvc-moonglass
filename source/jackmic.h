// Chooses between the 3DS's own mic and the one on the audio jack.
//
// Normally the console picks by itself, and it ignores sources that do not look
// like a phone headset. The codec has an override for that choice (page 100,
// register 69: bit 7 = override on, bit 6 = external), as documented by libn3ds.
#pragma once
#include <3ds.h>

typedef enum { JACK_OFF, JACK_ON, JACK_FAILED } JackState;

// What the B button chooses (kept as a number in the settings file).
typedef enum { MIC_JACK, MIC_OWN, MIC_JACK_ALWAYS, MIC_CHOICES } MicChoice;

// MIC_JACK uses the jack while something is plugged in, MIC_JACK_ALWAYS also
// when the console notices no plug (a 3-pole plug that is only halfway in).
// MIC_OWN gives the choice back. Call about once a second; writes only when needed.
JackState jackmic_step(MicChoice want);
void      jackmic_release(void);
Result    jackmic_error(void);
u8        jackmic_register(void);     // last value read, for the log
