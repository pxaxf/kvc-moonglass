// Runs the SD card work on a PC, in a folder that stands in for the card.
#include "../source/fix.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#undef assert
#define assert(x) do { if (!(x)) { printf("FAILED line %d: %s\n", __LINE__, #x); exit(1); } } while (0)
static void put(const char *p, const char *t) { FILE *f = fopen(p, "wb"); assert(f); fputs(t, f); fclose(f); }
static bool has(const char *p, const char *t) { char b[99] = ""; FILE *f = fopen(p, "rb"); if (!f) return false; size_t n = fread(b, 1, 98, f); b[n] = 0; fclose(f); return !strcmp(b, t); }
static bool gone(const char *p) { struct stat s; return stat(p, &s) != 0; }
#define T "00040000001B5100"
static uint32_t H[9][2]; static int hn;
static void hit(uint32_t a, uint32_t b) { H[hn][0] = a; H[hn++][1] = b; }
int main(void)
{
	uint8_t h[32], good[32];
	assert(!system("rm -rf sd && mkdir -p sd/3ds/moonfix sd/luma/plugins/" T " sd/luma/titles/" T "/romfs sd/luma/titles/00040000001B5000"));
	fix_root = "sd";
	// SHA-256: published vectors, and lengths around the padding edges against sha256sum
	put("t.bin", "abc"); assert(sha256_file("t.bin", h) && h[0] == 0xba && h[1] == 0x78 && h[31] == 0xad);
	put("t.bin", "");    assert(sha256_file("t.bin", h) && h[0] == 0xe3 && h[31] == 0x55);
	static const int len[] = { 55, 56, 63, 64, 65, 65535, 65536, 65537, 200000 };
	for (int i = 0; i < 9; i++) {
		char c[200], want[65], got[65];
		snprintf(c, 200, "head -c %d /dev/urandom > t.bin; sha256sum t.bin", len[i]);
		FILE *p = popen(c, "r"); assert(p && fread(want, 1, 64, p) == 64); want[64] = 0; pclose(p);
		assert(sha256_file("t.bin", h));
		for (int j = 0; j < 32; j++) sprintf(got + j * 2, "%02x", h[j]);
		assert(!strcmp(want, got));
	}
	// empty folders are nothing; other games are never touched
	assert(fix_plugins() == ST_NONE && fix_mods() == ST_FOUND);
	assert(fix_set_plugins(false) == 0);
	put("sd/luma/plugins/" T "/cheat.3gx", "plugin"); put("sd/luma/plugins/default.3gx", "all"); put("sd/luma/titles/" T "/code.ips", "mod");
	put("sd/luma/titles/00040000001B5000/code.ips", "ultrasun");
	assert(fix_plugins() == ST_FOUND && fix_set_plugins(false) == 2 && fix_plugins() == ST_OFF);
	assert(fix_set_mods(false) == 1 && fix_mods() == ST_OFF && gone("sd/luma/titles/" T));
	assert(has("sd/luma/titles/" T "_off/code.ips", "mod") && has("sd/luma/titles/00040000001B5000/code.ips", "ultrasun"));
	assert(fix_set_mods(false) == 0);                                   // twice does nothing
	assert(fix_set_mods(true) == 1 && has("sd/luma/titles/" T "/code.ips", "mod") && fix_mods() == ST_FOUND);
	assert(fix_set_plugins(true) == 2 && has("sd/luma/plugins/" T "/cheat.3gx", "plugin") && has("sd/luma/plugins/default.3gx", "all"));
	// something new put in place while the old one is set aside: neither is lost
	assert(fix_set_mods(false) == 1); assert(!mkdir("sd/luma/titles/" T, 0755)); put("sd/luma/titles/" T "/code.ips", "mod2");
	assert(fix_set_mods(true) == 0 && has("sd/luma/titles/" T "/code.ips", "mod2"));
	assert(fix_set_mods(false) == 1 && has("sd/luma/titles/" T "_off2/code.ips", "mod2") && has("sd/luma/titles/" T "_off/code.ips", "mod"));
	assert(!mkdir("sd/luma/titles/" T, 0755) && fix_set_mods(true) == 1 && has("sd/luma/titles/" T "/code.ips", "mod2"));
	// the user's own code.ips: one normal record, one repeated byte
	assert(!system("mkdir -p sd/luma/titles/" T " && rm -f sd/luma/titles/" T "/*") && fix_own_patch(hit) == OWN_NONE);
	FILE *ip = fopen("sd/luma/titles/" T "/code.ips", "wb"); fwrite("PATCH\x22\x0C\xF0\0\4abcd\1\0\0\0\0\1\0\xff" "EOF", 1, 5 + 9 + 8 + 3, ip); fclose(ip);
	assert(fix_own_patch(hit) == OWN_READ && hn == 2 && H[0][0] == 0x320CF0 && H[0][1] == 0x320CF4 && H[1][0] == 0x110000 && H[1][1] == 0x110100);
	put("sd/luma/titles/" T "/code.ips", "PATCHab"); assert(fix_own_patch(hit) == OWN_UNREADABLE);
	put("sd/luma/titles/" T "/code.bps", "x"); assert(fix_own_patch(hit) == OWN_UNREADABLE);
	// Luma3DS
	put("new.firm", "FIRM new Luma3DS v1"); assert(sha256_file("new.firm", good));
	put("sd/boot.firm", "FIRM old Luma3DS v1");
	assert(fix_luma_update(0, "new.firm", good) == LU_UNKNOWN && fix_luma_update(0x0D0500, "new.firm", good) == LU_CURRENT);
	assert(fix_luma_update(0x070500, "new.firm", good) == LU_TOO_OLD);
	uint8_t bad[32] = { 0 };
	assert(fix_luma_update(0x0D0301, "new.firm", bad) == LU_BAD_COPY && fix_luma_update(0x0D0301, "missing", good) == LU_BAD_COPY);
	assert(has("sd/boot.firm", "FIRM old Luma3DS v1") && gone("sd/boot_new.firm") && gone("sd/boot_before_moonfix.firm"));
	assert(fix_luma_update(0x0D0301, "new.firm", good) == LU_DONE);
	assert(has("sd/boot.firm", "FIRM new Luma3DS v1") && has("sd/boot_before_moonfix.firm", "FIRM old Luma3DS v1") && gone("sd/boot_new.firm"));
	assert(fix_luma_update(0x0D0301, "new.firm", good) == LU_DONE && has("sd/boot_before_moonfix.firm", "FIRM old Luma3DS v1"));
	put("sd/boot.firm", "FIRM some other loader");
	assert(fix_luma_update(0x0D0301, "new.firm", good) == LU_NOT_LUMA && has("sd/boot.firm", "FIRM some other loader"));
	remove("sd/boot.firm");                                             // started from the console's memory
	assert(fix_luma_update(0x0D0301, "new.firm", good) == LU_DONE && has("sd/boot.firm", "FIRM new Luma3DS v1"));
	assert(fix_sd_test(8, NULL) == SD_OK && gone("sd/3ds/moonfix/test.bin"));
	// mod menus: needs the real files in ../romfs/menu
	if (!gone("../romfs/menu/Language/German.txt")) {
#define D "sd/luma/plugins/" T "/"
		assert(!system("rm -rf sd/luma") && fix_menu_installed() == -1);
		assert(fix_menu_install(0, "../romfs/menu") && fix_menu_installed() == 0 && fix_plugins() == ST_FOUND);
		assert(!gone(D "KvCMoonMods.3gx") && gone(D "KvCMoonMods.3gx.new"));
		assert(fix_menu_install(1, "../romfs/menu") && fix_menu_installed() == 1 && !gone("sd/AlolanCTRPluginFramework/Language/German.txt") && gone(D "KvCMoonMods.3gx"));
		// a plugin of the user's is set aside with its folder, and comes back
		put(D "mine.3gx", "mine"); assert(fix_menu_installed() == -1);
		assert(fix_menu_install(0, "../romfs/menu") && gone(D "mine.3gx") && has("sd/luma/plugins/" T "_off/mine.3gx", "mine"));
		put("sd/luma/plugins/default.3gx", "all");
		assert(fix_menu_install(0, "../romfs/menu") && gone("sd/luma/plugins/default.3gx") && fix_menu_installed() == 0);
		assert(fix_set_plugins(false) == 1 && fix_menu_installed() == -1 && fix_plugins() == ST_OFF);
		assert(fix_set_plugins(true) == 2 && fix_menu_installed() == 0);
		assert(!fix_menu_install(1, "nowhere") && fix_menu_installed() == 0);
		assert(fix_menu_install(2, "../romfs/menu") && fix_menu_installed() == 2 && fix_menu_install(0, "../romfs/menu") && fix_menu_installed() == 0);
		assert(!fix_menu_outdated()); put("sd/luma/plugins/" T "/KvCMoonMods.3gx", "old"); assert(fix_menu_outdated() && fix_menu_install(0, "../romfs/menu") && !fix_menu_outdated());
		puts("mod menus tested");
	}
	puts("all passed");
	return 0;
}
