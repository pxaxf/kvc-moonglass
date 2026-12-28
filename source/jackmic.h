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

// MIC_JACK and MIC_JACK_ALWAYS ("half plugged") both use the jack whatever the
// console's plug detection says: it does not notice every plug. They differ in the
// help on the screen. MIC_OWN gives the choice back.
// Call about once a second; writes only when needed.
JackState jackmic_step(MicChoice want);
void      jackmic_release(void);
void      jackmic_again(bool deep);   // choose the jack anew, for a plug that came later
u8        jackmic_detect(void);       // plug detection register, for the log
Result    jackmic_error(void);
u8        jackmic_register(void);     // last value read, for the log
