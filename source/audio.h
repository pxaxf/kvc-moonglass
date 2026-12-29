// Software mixer: one music stream, effect voices, engine and tyre loops. 32 kHz stereo.
#pragma once
#include "common.h"
#include "sfx_ids.h"
enum { M_NONE=-1, M_TITLE, M_RACE1, M_RACE2, M_RACE3, M_BOSS1, M_BOSS2, M_BOSS3, M_GARAGE };
#define MIX_RATE 32000
void audio_init(void); void audio_close(void);
void music(int id);                                       // starts when different, streams from romfs
void sfx(int id,float vol,float pan,float pitch);
void engine_sound(float rpm,float vol,float screech);     // vol 0 = off
void music_speed(float s);                                // slow motion pitches the music down
void audio_mix(int16_t *out,int frames);                  // called by the platform's sound thread
extern float g_musvol,g_sfxvol;
#define MAXTRK 64
bool music_pump(void);                                    // decodes ahead, called by a worker thread
void music_next(void); void music_play(int track); int music_kind(void);
const char *track_name(int i); extern int g_ntrk; extern bool g_radio; extern volatile int g_now,g_nowt;     // the player's own songs
