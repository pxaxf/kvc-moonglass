// What Moonfix does to the SD card. Plain C and stdio, so it is tested on a PC.
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define TITLE_ID     "00040000001B5100"          // Pokemon Ultra Moon
#define NEW_LUMA     0x0D0500                    // 13.5, carried in romfs
#define NEW_LUMA_STR "13.5"

typedef enum { ST_NONE, ST_FOUND, ST_OFF, ST_ERROR } State;     // nothing there / active / set aside / could not be changed

extern const char *fix_root;                     // "sdmc:"

State fix_plugins(void);                         // current state
State fix_mods(void);
int   fix_set_plugins(bool on);                  // things renamed, -1 = error
int   fix_set_mods(bool on);

// The mod menus Moonfix carries. Luma3DS loads one plugin per game, so one at a time.
typedef struct { const char *file, *name; uint8_t sha[32]; } Menu;
#define MENUS 3
extern const Menu fix_menu[MENUS];
int  fix_menu_installed(void);                   // which one is alone in the folder, -1 = none
bool fix_menu_outdated(void);                    // KvC Moon Mods are installed, but not the version carried here
bool fix_menu_install(int which, const char *src_dir);   // src_dir holds the .3gx files and Language/

// A code patch of the user's own (code.ips): calls hit() for every changed piece of the game's program.
typedef enum { OWN_NONE, OWN_READ, OWN_UNREADABLE } OwnPatch;       // unreadable: code.bin, .bps or .ups, which cannot be compared
OwnPatch fix_own_patch(void (*hit)(uint32_t from, uint32_t to));

typedef enum { LU_DONE, LU_CURRENT, LU_TOO_OLD, LU_NOT_LUMA, LU_BAD_COPY, LU_WRITE, LU_UNKNOWN } LumaResult;
LumaResult fix_luma_check(uint32_t version);     // LU_DONE = an update is possible
LumaResult fix_luma_update(uint32_t version, const char *src, const uint8_t sha[32]);

typedef enum { SD_OK, SD_BAD, SD_WRITE, SD_SKIPPED } SdResult;
SdResult   fix_sd_test(int megabytes, bool (*progress)(int percent));

bool sha256_file(const char *path, uint8_t out[32]);
bool checked_copy(const char *from, const char *to, const uint8_t sha[32]);     // over a second name, compared before it counts
