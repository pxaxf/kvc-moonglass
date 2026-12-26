// HeartGold: finds the game on the SD card, fits the mods to it and hands them to TWiLight Menu++ as cheats.
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "../heartgold/mods.h"

#define HG_GAMES 4
typedef struct {
	char     path[300];               // full path
	char     code[5];                 // IPKE, IPKD, ...
	uint32_t crc;                     // of the header, as TWiLight Menu++ calculates it
	uint32_t at[HG_SITES];            // where each pattern lies in the DS's memory, 0 = not there
	bool     fits[HG_MODS];
	bool     readable;                // the game's code could be unpacked
	uint32_t *code_of[HG_MODS];       // the changes, as the switcher in the game reads them
	int      words[HG_MODS];
} HgGame;
extern HgGame hg_game[HG_GAMES];
extern int    hg_games;

bool hg_menu_there(void);                                       // TWiLight Menu++ on the card
bool hg_icons_there(void);                                      // what icons on the HOME Menu need (nds-bootstrap forwarder pack)
int  hg_find(void (*step)(void));                               // searches the card, returns the number of games
uint32_t hg_size(const HgGame *g);                              // bytes of the code with all mods
bool hg_fits(int mod);                                          // in every game found
int  hg_foreign(void);                                          // other cheats that are switched on for these games

// "Mods" in the menu that opens during the game: nds-bootstrap 2.9.1 with that page added (dsmenu/bootstrap), installed as its
// "nightly" version, which only the games found here are told to use. The normal one stays as it is.
bool hg_page_on(void);
bool hg_page_set(bool on, const char *src);                     // src: the file carried here

typedef enum { HG_OK, HG_NO_GAME, HG_WRITE, HG_DAMAGED } HgResult;
HgResult hg_save(const bool on[HG_MODS]);                       // writes usrcheat.dat, other games and cheats stay
