// What the app and the background module both need to know.
#pragma once
#include <3ds.h>
#include <stdio.h>
#include "proto.h"

#define CAST_APP_TID     0x000400000F4BC000ull
#define CAST_MODULE_TID  0x0004013000F4BC02ull
#define CAST_MODULE_FILE "/luma/sysmodules/0004013000F4BC02.cxi"
#define CAST_DIR         "sdmc:/3ds/mooncast"
#define CAST_CONFIG      CAST_DIR "/settings.txt"
#define CAST_STATUS      CAST_DIR "/status.txt"     // written by the module
#define CAST_LOG         CAST_DIR "/module.log"

typedef struct { int code, light; } Settings;        // code: 1000..9999

static inline bool settings_load(Settings *s)
{
	FILE *f = fopen(CAST_CONFIG, "r");
	if (!f) return false;
	Settings t = {0};
	bool ok = fscanf(f, "%d %d", &t.code, &t.light) == 2 && t.code >= 1000 && t.code <= 9999;
	fclose(f);
	if (ok) *s = t;
	return ok;
}

// The module's state for the app: 0 no Wi-Fi, 1 waiting for the PC, 2 streaming
typedef struct { int state; unsigned ip; } LiveStatus;
