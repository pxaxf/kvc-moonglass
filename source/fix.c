#include "fix.h"
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>

const char *fix_root = "sdmc:";
#define P 300
#define ASIDE 9

static void full(char *o, const char *p) { snprintf(o, P, "%s%s", fix_root, p); }
static void aside(char *o, const char *p, int i)
{
	if (i) snprintf(o, P, "%s%s_off%d", fix_root, p, i + 1);
	else   snprintf(o, P, "%s%s_off", fix_root, p);
}
static bool there(const char *p) { struct stat s; return stat(p, &s) == 0; }

// An empty folder changes nothing in the game.
static bool active(const char *p)
{
	struct stat s;
	if (stat(p, &s)) return false;
	if (!S_ISDIR(s.st_mode)) return true;
	DIR *d = opendir(p);
	if (!d) return true;
	bool any = false;
	for (struct dirent *e; !any && (e = readdir(d));) any = strcmp(e->d_name, ".") && strcmp(e->d_name, "..");
	closedir(d);
	return any;
}

// What Luma3DS loads into the game: its own plugin, the one for every game, and a remembered choice.
static const char *const PLUGINS[] = { "/luma/plugins/" TITLE_ID, "/luma/plugins/default.3gx", "/luma/plugins/user_param.bin", NULL };
static const char *const MODS[]    = { "/luma/titles/" TITLE_ID, NULL };

static State state(const char *const *l)
{
	State r = ST_NONE;
	char a[P];
	for (; *l; l++) {
		full(a, *l);
		if (active(a)) return ST_FOUND;
		for (int i = 0; i < ASIDE; i++) { aside(a, *l, i); if (there(a)) r = ST_OFF; }
	}
	return r;
}

static int set(const char *const *l, bool on)
{
	int n = 0;
	bool bad = false;
	char a[P], b[P];
	for (; *l; l++) {
		full(a, *l);
		if (!on) {
			if (!active(a)) continue;
			int i = 0;
			while (i < ASIDE && (aside(b, *l, i), there(b))) i++;
			if (i == ASIDE || rename(a, b)) bad = true; else n++;
		} else {
			if (active(a)) continue;                     // never over something that is in use
			int i = ASIDE - 1;
			while (i >= 0 && (aside(b, *l, i), !there(b))) i--;
			if (i < 0) continue;
			if (there(a)) rmdir(a);                      // only removes an empty folder
			if (rename(b, a)) bad = true; else n++;
		}
	}
	return bad ? -1 : n;
}

State fix_plugins(void) { return state(PLUGINS); }
State fix_mods(void)    { return state(MODS); }
int   fix_set_plugins(bool on) { return set(PLUGINS, on); }
int   fix_set_mods(bool on)    { return set(MODS, on); }

// ---------------------------------------------------------------- SHA-256 (FIPS 180-4)
static const uint32_t K[64] = {
	0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,
	0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,
	0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,
	0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2 };
#define ROR(x, n) ((x) >> (n) | (x) << (32 - (n)))
static void block(uint32_t h[8], const uint8_t *p)
{
	uint32_t w[64], v[8];
	for (int i = 0; i < 16; i++) w[i] = (uint32_t)p[i*4] << 24 | p[i*4+1] << 16 | p[i*4+2] << 8 | p[i*4+3];
	for (int i = 16; i < 64; i++) {
		uint32_t a = w[i-15], b = w[i-2];
		w[i] = w[i-16] + w[i-7] + (ROR(a, 7) ^ ROR(a, 18) ^ a >> 3) + (ROR(b, 17) ^ ROR(b, 19) ^ b >> 10);
	}
	memcpy(v, h, 32);
	for (int i = 0; i < 64; i++) {
		uint32_t t1 = v[7] + (ROR(v[4], 6) ^ ROR(v[4], 11) ^ ROR(v[4], 25)) + ((v[4] & v[5]) ^ (~v[4] & v[6])) + K[i] + w[i];
		uint32_t t2 = (ROR(v[0], 2) ^ ROR(v[0], 13) ^ ROR(v[0], 22)) + ((v[0] & v[1]) ^ (v[0] & v[2]) ^ (v[1] & v[2]));
		memmove(v + 1, v, 28);
		v[4] += t1;
		v[0] = t1 + t2;
	}
	for (int i = 0; i < 8; i++) h[i] += v[i];
}

bool sha256_file(const char *path, uint8_t out[32])
{
	static uint8_t buf[65536 + 128];
	uint32_t h[8] = { 0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19 };
	FILE *f = fopen(path, "rb");
	if (!f) return false;
	uint64_t total = 0;
	for (;;) {
		size_t n = fread(buf, 1, 65536, f);
		total += n;
		size_t m = n;
		bool last = n < 65536;
		if (last) {
			memset(buf + n, 0, 128);
			buf[n] = 0x80;
			m = (n + 9 + 63) / 64 * 64;
			for (int i = 0; i < 8; i++) buf[m - 1 - i] = (uint8_t)(total * 8 >> (8 * i));
		}
		for (size_t i = 0; i < m; i += 64) block(h, buf + i);
		if (last) break;
	}
	bool ok = !ferror(f);
	fclose(f);
	for (int i = 0; i < 32; i++) out[i] = (uint8_t)(h[i / 4] >> (24 - i % 4 * 8));
	return ok;
}

// ---------------------------------------------------------------- Luma3DS
// Only replace a boot.firm that is Luma3DS itself: some people start another loader from it.
static bool is_luma(const char *path)
{
	static char buf[4096 + 8];
	FILE *f = fopen(path, "rb");
	if (!f) return false;
	size_t keep = 0, n;
	bool hit = false, firm = false, first = true;
	while (!hit && (n = fread(buf + keep, 1, 4096, f)) > 0) {
		if (first) firm = n >= 4 && !memcmp(buf, "FIRM", 4);
		first = false;
		n += keep;
		for (size_t i = 0; !hit && i + 9 <= n; i++) hit = buf[i] == 'L' && !memcmp(buf + i, "Luma3DS v", 9);
		keep = n < 8 ? n : 8;
		memmove(buf, buf + n - keep, keep);
	}
	fclose(f);
	return firm && hit;
}

static bool copy(const char *from, const char *to)
{
	static uint8_t buf[65536];
	FILE *a = fopen(from, "rb"), *b = a ? fopen(to, "wb") : NULL;
	bool ok = b != NULL;
	for (size_t n; ok && (n = fread(buf, 1, sizeof buf, a)) > 0;) ok = fwrite(buf, 1, n, b) == n;
	if (a) { ok = ok && !ferror(a); fclose(a); }
	if (b && fclose(b)) ok = false;
	return ok;
}

// ---------------------------------------------------------------- mod menus
#define DIR_PLG "/luma/plugins/" TITLE_ID
const Menu fix_menu[MENUS] = {
	{ "KvCMoonMods.3gx", "KvC Moon Mods",
	  { 0x2d,0x8f,0x8f,0xcb,0x42,0xcd,0x1a,0x14,0x13,0x04,0xe2,0xad,0x58,0x24,0xf2,0x67,0xb7,0x39,0xe5,0x6f,0x11,0xf1,0xa7,0xe5,0x00,0x82,0x1a,0xb5,0x47,0x76,0x0c,0xc7 } },
	{ "AlolanCTRPluginFramework.3gx", "Alolan menu",
	  { 0xbd,0x08,0xd7,0x92,0x7c,0xdf,0x8f,0xdd,0x81,0x25,0x90,0xbc,0x39,0x68,0x3c,0x3b,0x6d,0x8a,0xf1,0x82,0xfb,0x7a,0x75,0x6a,0x15,0xfc,0xca,0x21,0x69,0x1c,0xd6,0x01 } },
	{ "Multi-PokemonFramework.3gx", "Multi-Pokemon menu",
	  { 0x6d,0xae,0x9d,0xa2,0x12,0xcb,0x16,0xf7,0x9b,0xdb,0x02,0xe7,0x99,0x57,0x04,0xe8,0xa5,0x36,0x5a,0x72,0xaa,0xeb,0xea,0xa2,0xd2,0xff,0x68,0x21,0x13,0xaf,0x1f,0x0e } },
};

// Looks at every .3gx in the folder. Luma3DS takes the first one it meets, so there must be only one.
static void count(int *ours, int *others)
{
	char p[P];
	*ours = -1; *others = 0;
	full(p, DIR_PLG);
	DIR *d = opendir(p);
	if (!d) return;
	int n = 0;
	for (struct dirent *e; (e = readdir(d));) {
		size_t l = strlen(e->d_name);
		if (l < 5 || strcasecmp(e->d_name + l - 4, ".3gx")) continue;
		int k = 0;
		while (k < MENUS && strcasecmp(e->d_name, fix_menu[k].file)) k++;
		if (k == MENUS) ++*others; else { *ours = k; n++; }
	}
	closedir(d);
	if (n > 1) *ours = -1;
}
int fix_menu_installed(void) { int a, b; count(&a, &b); return b ? -1 : a; }

bool fix_menu_outdated(void)
{
	char p[P];
	uint8_t got[32];
	if (fix_menu_installed() != 0) return false;
	snprintf(p, P, "%s" DIR_PLG "/%s", fix_root, fix_menu[0].file);
	return !sha256_file(p, got) || memcmp(got, fix_menu[0].sha, 32);
}

static bool checked_copy(const char *from, const char *to, const uint8_t sha[32])
{
	uint8_t got[32];
	char tmp[P + 8];
	snprintf(tmp, sizeof tmp, "%s.new", to);
	if (!copy(from, tmp) || (sha && (!sha256_file(tmp, got) || memcmp(got, sha, 32)))) { remove(tmp); return false; }
	remove(to);
	if (rename(tmp, to)) { remove(tmp); return false; }
	return true;
}

bool fix_menu_install(int w, const char *src)
{
	static const char *const LANG[] = { "English", "French", "German", "Italian", "Japanese", "Spanish" };
	char a[P], b[P];
	uint8_t got[32];
	snprintf(a, P, "%s/%s", src, fix_menu[w].file);
	if (!sha256_file(a, got) || memcmp(got, fix_menu[w].sha, 32)) return false;
	int ours, others;
	count(&ours, &others);
	// somebody else's plugin, or one meant for every game: set aside, not overwritten
	full(b, "/luma/plugins/default.3gx");
	char c[P]; full(c, "/luma/plugins/user_param.bin");
	if (others || there(b) || there(c)) if (fix_set_plugins(false) < 0) return false;
	full(b, "/luma");              mkdir(b, 0777);
	full(b, "/luma/plugins");      mkdir(b, 0777);
	full(b, DIR_PLG);              mkdir(b, 0777);
	snprintf(b, P, "%s" DIR_PLG "/%s", fix_root, fix_menu[w].file);
	if (!checked_copy(a, b, fix_menu[w].sha)) return false;
	for (int i = 0; i < MENUS; i++) if (i != w) { snprintf(b, P, "%s" DIR_PLG "/%s", fix_root, fix_menu[i].file); remove(b); }
	if (w == 1) {                                    // the Alolan menu reads its texts from the card
		full(b, "/AlolanCTRPluginFramework"); mkdir(b, 0777);
		full(b, "/AlolanCTRPluginFramework/Language"); mkdir(b, 0777);
		for (int i = 0; i < 6; i++) {
			snprintf(a, P, "%s/Language/%s.txt", src, LANG[i]);
			snprintf(b, P, "%s/AlolanCTRPluginFramework/Language/%s.txt", fix_root, LANG[i]);
			if (!checked_copy(a, b, NULL)) return false;
		}
	}
	return fix_menu_installed() == w;
}

// ---------------------------------------------------------------- the user's own code patch
OwnPatch fix_own_patch(void (*hit)(uint32_t, uint32_t))
{
	char p[P];
	static const char *const OTHER[] = { "code.bin", "code.bps", "code.ups" };
	for (int i = 0; i < 3; i++) { snprintf(p, P, "%s/luma/titles/" TITLE_ID "/%s", fix_root, OTHER[i]); if (there(p)) return OWN_UNREADABLE; }
	full(p, "/luma/titles/" TITLE_ID "/code.ips");
	FILE *f = fopen(p, "rb");
	if (!f) return OWN_NONE;
	uint8_t b[5];
	OwnPatch r = fread(b, 1, 5, f) == 5 && !memcmp(b, "PATCH", 5) ? OWN_READ : OWN_UNREADABLE;
	while (r == OWN_READ) {
		if (fread(b, 1, 3, f) != 3) { r = OWN_UNREADABLE; break; }
		if (!memcmp(b, "EOF", 3)) break;
		uint32_t at = 0x100000u + ((uint32_t)b[0] << 16 | b[1] << 8 | b[2]);      // the program starts at 0x100000
		if (fread(b, 1, 2, f) != 2) { r = OWN_UNREADABLE; break; }
		uint32_t n = b[0] << 8 | b[1];
		if (n) fseek(f, n, SEEK_CUR);
		else { if (fread(b, 1, 3, f) != 3) { r = OWN_UNREADABLE; break; } n = b[0] << 8 | b[1]; }
		if (hit) hit(at, at + n);
	}
	fclose(f);
	return r;
}

// ---------------------------------------------------------------- Luma3DS, continued
LumaResult fix_luma_check(uint32_t v)
{
	char boot[P];
	full(boot, "/boot.firm");
	if (!v) return LU_UNKNOWN;
	if (v >= NEW_LUMA) return LU_CURRENT;
	if (v < 0x080000) return LU_TOO_OLD;             // before boot9strap: needs the full guide
	if (there(boot) && !is_luma(boot)) return LU_NOT_LUMA;
	return LU_DONE;
}

LumaResult fix_luma_update(uint32_t v, const char *src, const uint8_t sha[32])
{
	LumaResult c = fix_luma_check(v);
	if (c != LU_DONE) return c;
	char boot[P], fresh[P], old[P];
	uint8_t got[32];
	full(boot, "/boot.firm");
	full(fresh, "/boot_new.firm");
	full(old, "/boot_before_moonfix.firm");
	if (!sha256_file(src, got) || memcmp(got, sha, 32)) return LU_BAD_COPY;
	if (sha256_file(boot, got) && !memcmp(got, sha, 32)) return LU_DONE;     // already there: keep the first backup
	if (!copy(src, fresh)) { remove(fresh); return LU_WRITE; }
	if (!sha256_file(fresh, got) || memcmp(got, sha, 32)) { remove(fresh); return LU_BAD_COPY; }
	// From here a good boot.firm exists under one name or another at every moment.
	bool had = there(boot);
	if (had) {
		if (there(old) && remove(old)) { remove(fresh); return LU_WRITE; }
		if (rename(boot, old)) { remove(fresh); return LU_WRITE; }
	}
	if (rename(fresh, boot)) {
		if (had) rename(old, boot);
		remove(fresh);
		return LU_WRITE;
	}
	return LU_DONE;
}

// ---------------------------------------------------------------- SD card
static uint32_t next(uint32_t *s) { *s ^= *s << 13; *s ^= *s >> 17; *s ^= *s << 5; return *s; }

SdResult fix_sd_test(int mb, bool (*progress)(int))
{
	enum { N = 256 * 1024 };
	char p[P];
	full(p, "/3ds/moonfix/test.bin");
	uint32_t *buf = malloc(N);
	if (!buf) return SD_SKIPPED;
	SdResult r = SD_OK;
	int blocks = mb * 4;
	for (int pass = 0; pass < 2 && r == SD_OK; pass++) {
		uint32_t s = 0x51F15EED;
		FILE *f = fopen(p, pass ? "rb" : "wb");
		if (!f) { r = pass ? SD_BAD : SD_WRITE; break; }
		setvbuf(f, NULL, _IONBF, 0);
		for (int b = 0; b < blocks && r == SD_OK; b++) {
			if (!pass) {
				for (int i = 0; i < N / 4; i++) buf[i] = next(&s);
				if (fwrite(buf, 1, N, f) != N) r = SD_WRITE;
			} else {
				if (fread(buf, 1, N, f) != N) r = SD_BAD;
				for (int i = 0; i < N / 4 && r == SD_OK; i++) if (buf[i] != next(&s)) r = SD_BAD;
			}
			if (progress && !progress((pass * blocks + b + 1) * 50 / blocks)) { r = SD_SKIPPED; }
		}
		if (fclose(f) && r == SD_OK) r = pass ? SD_BAD : SD_WRITE;
	}
	free(buf);
	remove(p);
	return r;
}
