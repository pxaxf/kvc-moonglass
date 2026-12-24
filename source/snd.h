// Plays a stream of 16-bit sound through the CSND chip, which unlike the DSP
// needs no firmware file on the SD card.
#pragma once
#include <3ds.h>

#define SND_RING 32768                     // samples per channel

bool snd_init(void);
void snd_exit(void);
bool snd_prepare(int rate, int channels);  // stops what is playing; the ring is empty again
int  snd_room(void);                       // samples that fit now
void snd_write(const s16 *in, int n);      // NULL = silence
void snd_start(void);
void snd_stop(void);
u64  snd_played(void);                     // samples since snd_start()
bool snd_ran_dry(void);
