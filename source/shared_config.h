// What the app and the outside module both need to know. The app writes the
// settings file; the module reads it when it starts and when the app closes.
#pragma once
#include <3ds.h>
#include <stdio.h>

#define MG_VERSION      "2.9.0"
#define MG_APP_TID      0x000400000F4B5600ull
#define MG_MODULE_TID   0x0004013000F4B502ull
#define MG_MODULE_FILE  "/luma/sysmodules/0004013000F4B502.cxi"
#define MG_OTHER_TID    0x0004013000F1D302ull      // 3DS Recorder's module: same mic chip
#define MG_DIR          "sdmc:/3ds/moonglass"
#define MG_CONFIG       MG_DIR "/settings.txt"
#define MG_LOG          MG_DIR "/outside.log"
#define MG_VIDEOS       "sdmc:/Moonglass"

typedef enum { SRC_TOP, SRC_BOTH, SRC_CAM_BACK, SRC_CAM_FRONT, SRC_COUNT } Source;
typedef enum { HK_L_SELECT, HK_R_SELECT, HK_X_SELECT, HK_COUNT } Hotkey;

typedef struct { int gain, mode, front, source, hotkey, mic, shape; } Settings;   // mic: a MicChoice; shape: of the app's own videos

static inline u32 hotkey_mask(int h)
{
	return h == HK_R_SELECT ? KEY_R | KEY_SELECT : h == HK_X_SELECT ? KEY_X | KEY_SELECT : KEY_L | KEY_SELECT;
}

static inline bool settings_load(Settings *s)
{
	FILE *f = fopen(MG_CONFIG, "r");
	if (!f) return false;
	Settings t = {0};
	bool ok = fscanf(f, "%d %d %d %d %d %d %d", &t.gain, &t.mode, &t.front, &t.source, &t.hotkey, &t.mic, &t.shape) >= 5
	       && t.mic >= 0 && t.mic <= 2 && t.shape >= 0 && t.shape <= 3
	       && t.gain >= 0 && t.gain <= 119 && t.source >= 0 && t.source < SRC_COUNT
	       && t.hotkey >= 0 && t.hotkey < HK_COUNT;
	fclose(f);
	if (ok) *s = t;
	return ok;
}
