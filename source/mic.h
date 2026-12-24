// Microphone capture. The console itself routes the audio jack's mic contact
// to the same input as the built-in mic; there is no software switch for it.
#pragma once
#include <3ds.h>

bool mic_setup(void);
void mic_teardown(void);         // restores the previous system gain
bool mic_start(void);
void mic_stop(void);
void mic_set_gain(int gain);     // 0..119

// Copies new samples (32728.498 Hz, signed 16 bit mono). Never blocks.
int  mic_read(s16 *dst, int max);
// Drops everything captured so far.
void mic_discard(void);
#ifdef MOONGLASS_MODULE
void mic_want(int choice);           // before mic_start()
void mic_step(void);             // call often: decides who has the chip
#endif
