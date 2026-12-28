// Turns camera frames and mic samples into .avi files on the SD card.
#pragma once
#include <3ds.h>
#include "camera.h"
#include "level.h"

// camera_app: written like the 3DS Camera's own videos, into its folder
typedef struct { int w, h, fps; const char *name; bool camera_app; } Mode;

typedef enum { REC_OK, REC_WRITE_ERROR } RecError;

typedef struct {
	u32 ring, index, jpeg, stack;        // bytes, entries, bytes, bytes
	int media_cores[3], media_prio;      // cores in order of preference, -1 = none
	int writer_core, writer_prio;
	int quality;                         // JPEG, 1..100
	int audio_div;                       // sample rate = 32728 / audio_div
	const char *dir;                     // "sdmc:/Moonglass"
} RecorderSetup;

bool recorder_setup(const RecorderSetup *s);
void recorder_teardown(void);

// Where pictures come from; the camera unless changed.
extern Frame *(*frame_acquire)(u32 last_seq);
extern void   (*frame_release)(Frame *f);

bool recorder_start(const Mode *m);      // false if the last file is still being saved
void recorder_stop(void);                // returns at once; see recorder_saving()

bool     recorder_active(void);
bool     recorder_saving(void);
int      recorder_seconds(void);
int      recorder_repeated_pct(void);
u32      recorder_bytes_per_sec(void);   // average of the current or last clip, 0 = none yet
RecError recorder_error(void);           // stays set until the next start
const char *recorder_path(void);

// The media thread also owns the meter and the AUTO gain.
Level recorder_level(void);
void  recorder_mute_level(int ms);         // while the mic changes: the other one is no sound from the jack
int   recorder_gain(void);
void  recorder_set_gain(int gain);
void  recorder_autogain(void);
bool  recorder_autogain_active(void);
