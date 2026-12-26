// The app's HeartGold part on a PC:  hg_tool <card> [mod ...]
#include "../source/hg.h"
#include "../source/fix.h"
#include <stdio.h>
#include <string.h>
int main(int c, char **v)
{
	fix_root = v[1];
	printf("menu %d, games %d\n", hg_menu_there(), hg_find(NULL));
	for (int g = 0; g < hg_games; g++) {
		printf("%s %s crc %08x readable %d missing:", hg_game[g].path, hg_game[g].code, hg_game[g].crc, hg_game[g].readable);
		for (int m = 0; m < HG_MODS; m++) { if (!hg_game[g].fits[m]) printf(" %s", HG_MOD[m].id); }
		printf(" | %d bytes for all\n", hg_size(&hg_game[g]));
	}
	bool on[HG_MODS] = { 0 };
	for (int i = 2; i < c; i++) for (int m = 0; m < HG_MODS; m++) on[m] |= !strcmp(v[i], HG_MOD[m].id);
	printf("foreign on %d, save %d\n", hg_foreign(), hg_save(on));
	for (int i = 2; i < c; i++) if (v[i][0] == '+' || v[i][0] == '-') { bool o = v[i][0] == '+'; int r = hg_page_set(o, "dsmenu/bootstrap/nds-bootstrap-nightly.nds"); printf("page: set %d, on %d\n", r, hg_page_on()); }
	return 0;
}
