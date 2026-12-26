// The mod menu for DS games: the table that the app writes, the switcher reads and the "Mods" page in the game shows.
// It is one Action Replay code: C2000000 <length>, then this table, then the switcher's program.
#pragma once
#include <stdint.h>
#define MENU_MAGIC "KvCMods1"
enum { C_NONE, C_RIGHT, C_LEFT, C_UP, C_DOWN, C_A, C_B, C_X, C_Y, C_ALL };      // held together with L and R
typedef struct {
	char     name[24];
	uint8_t  want, kept;           // switched on; was on before everything was switched off
	uint8_t  group;                // of these only one can be on, 0 = no matter
	uint8_t  combo;                // 0x80 = in battles only from the next one on
	uint8_t  now, fade;            // the switcher's own
	uint16_t at;                   // the changes: distance from the table
} MenuEntry;
typedef struct {
	uint32_t jump;                 // to the program
	char     magic[8];
	uint8_t  count, held, frames, beep, rising, channel, spare[2];
	MenuEntry entry[];
} MenuTable;
// Changes: { address, two words that are there while this part of the game is loaded, number | buttons << 16,
//            then number times { address, half words, the original half words, the new ones } }, ends with FFFFFFFF
