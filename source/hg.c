#include "hg.h"
#include "fix.h"
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>

#define P 300
// TWiLight Menu++ and the icons on the HOME Menu (nds-bootstrap forwarders) read the same kind of file.
// An icon looks in its own folder first, and in TWiLight Menu++'s if there is none.
#define EXTRAS  "/_nds/TWiLightMenu/extras"
#define FORWARD "/_nds/ntr-forwarder"
#define FOLDER "KvC Moonfix"
HgGame hg_game[HG_GAMES];
int    hg_games;

static uint32_t rd(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }
static void     wr(uint8_t *p, uint32_t v) { p[0] = v; p[1] = v >> 8; p[2] = v >> 16; p[3] = v >> 24; }

static bool exists(const char *a, const char *b) { char p[P]; struct stat s; snprintf(p, P, "%s%s%s", fix_root, a, b); return !stat(p, &s); }
bool hg_menu_there(void) { return exists("/_nds/TWiLightMenu", ""); }
bool hg_icons_there(void) { return exists(FORWARD, "/sdcard.nds"); }
static int folders(const char *out[2])               // where the cheat file belongs
{
	int n = 0;
	if (hg_menu_there()) out[n++] = EXTRAS;
	if (exists(FORWARD, "/usrcheat.dat") || (!n && hg_icons_there())) out[n++] = FORWARD;
	return n;
}

// ---------------------------------------------------------------- reading the game
// Nintendo's "backwards" LZ. In: a block whose last 8 bytes describe it. Returns a new block, NULL = damaged.
static uint8_t *unpack(const uint8_t *in, uint32_t n, uint32_t *size)
{
	if (n < 8) return NULL;
	uint32_t a = rd(in + n - 8), grow = rd(in + n - 4), len = a & 0xFFFFFF, head = a >> 24;
	if (!grow || len > n || head < 8 || head > len || grow > 0x400000) return NULL;
	uint32_t total = n + grow;
	uint8_t *o = malloc(total);
	if (!o) return NULL;
	memcpy(o, in, n);
	uint32_t src = n - head, end = n - len, dst = total;
	while (src > end) {
		uint8_t f = o[--src];
		for (int i = 0; i < 8 && src > end; i++, f <<= 1) {
			if (!(f & 0x80)) { if (dst <= end) goto bad; o[--dst] = o[--src]; continue; }
			if (src < end + 2) goto bad;
			uint32_t v = o[src - 1] << 8 | o[src - 2];
			src -= 2;
			uint32_t c = (v >> 12) + 3, d = (v & 0xFFF) + 3;
			if (dst < end + c || dst + d > total) goto bad;
			while (c--) { dst--; o[dst] = o[dst + d]; }
		}
	}
	*size = total;
	return o;
bad:
	free(o);
	return NULL;
}

static uint8_t *load(FILE *f, uint32_t at, uint32_t n)
{
	if (!n || n > 0x400000 || fseek(f, at, SEEK_SET)) return NULL;
	uint8_t *b = malloc(n);
	if (b && fread(b, 1, n, f) != n) { free(b); b = NULL; }
	return b;
}

static uint32_t crc32(const uint8_t *p, int n)              // without the final inversion, like TWiLight Menu++
{
	uint32_t c = ~0u;
	while (n--) { c ^= *p++; for (int i = 0; i < 8; i++) c = c >> 1 ^ (c & 1 ? 0xEDB88320u : 0); }
	return c;
}

// The module's code: the main program (-1) or an overlay. *base = its address in the DS's memory.
static uint8_t *module(FILE *f, const uint8_t *h, int which, uint32_t *n, uint32_t *base)
{
	uint8_t *b, *u;
	if (which < 0) {
		*base = rd(h + 0x28); *n = rd(h + 0x2C);
		if (!(b = load(f, rd(h + 0x20), *n))) return NULL;
		for (uint32_t i = 28; i + 8 <= *n && i < 0x4000; i += 4)                   // the program's own description of itself
			if (rd(b + i) == 0xDEC00621 && rd(b + i + 4) == 0x2106C0DE) {
				uint32_t end = rd(b + i - 8);
				if (!end) return b;
				end -= *base;
				if (end > *n) { free(b); return NULL; }
				u = unpack(b, end, n); free(b); return u;
			}
		return b;
	}
	uint8_t e[32], fat[8];
	if ((uint32_t)which >= rd(h + 0x54) / 32 || fseek(f, rd(h + 0x50) + which * 32, SEEK_SET) || fread(e, 1, 32, f) != 32) return NULL;
	uint32_t file = rd(e + 24), pack = rd(e + 28);
	if (file >= rd(h + 0x4C) / 8 || fseek(f, rd(h + 0x48) + file * 8, SEEK_SET) || fread(fat, 1, 8, f) != 8) return NULL;
	*base = rd(e + 4); *n = rd(fat + 4) - rd(fat);
	if (pack >> 24 & 1 && (pack & 0xFFFFFF) && (pack & 0xFFFFFF) < *n) *n = pack & 0xFFFFFF;
	if (!(b = load(f, rd(fat), *n))) return NULL;
	if (!(pack >> 24 & 1)) return b;
	u = unpack(b, *n, n); free(b);
	return u;
}

static uint32_t find(const uint8_t *b, uint32_t n, const HgSite *s)     // offset + 1, 0 = not there or more than once
{
	uint32_t hit = 0;
	int k = 0;
	while (!s->mask[k]) k++;
	for (uint32_t i = 0; i + s->n <= n; i += 2) {
		if (b[i + k] != s->is[k]) continue;
		int j = k;
		while (j < s->n && (!s->mask[j] || b[i + j] == s->is[j])) j++;
		if (j < s->n) continue;
		if (hit) return 0;
		hit = i + 1;
	}
	return hit;
}

// ---------------------------------------------------------------- Action Replay codes
typedef struct { uint32_t w[400]; int n; } Words;
static void put(Words *o, uint32_t a, uint32_t b) { if (o->n + 2 <= 400) { o->w[o->n++] = a; o->w[o->n++] = b; } }

// Changes are made only while the original is in memory: a module that is not loaded, or already changed, is left alone.
static bool build(Words *o, const HgMod *m, const HgGame *g, uint8_t *const *b, const uint32_t *n, const uint32_t *base)
{
	o->n = 0;
	for (int i = 0; i < m->parts;) {
		const HgPart *p = &m->part[i];
		const HgSite *s = &HG_SITE[p->site];
		if (!g->at[p->site]) return false;
		int mi = s->module < 0 ? 0 : s->module == 1 ? 1 : s->module == 2 ? 2 : 3;
		uint32_t a = g->at[p->site] + p->at, off = (a & ~3u) - base[mi];
		if (off + 8 > n[mi]) return false;
		if (p->key) {                                      // held buttons: put the original back first, then change it
			if (p->n != 2 && p->n != 4) return false;
			uint32_t was = p->was[0] | p->was[1] << 8, now = p->now[0] | p->now[1] << 8;
			put(o, 0x90000000 | a, now); put(o, 0x10000000 | a, was); put(o, 0xD2000000, 0);
			put(o, 0x94000130, (uint32_t)p->key << 16);
			put(o, 0x90000000 | a, was); put(o, 0x10000000 | a, now); put(o, 0xD2000000, 0);
			if (memcmp(b[mi] + (a - base[mi]), p->was, p->n)) return false;
			i++;
			continue;
		}
		put(o, 0x50000000 | (a & ~3u), rd(b[mi] + off));
		put(o, 0x50000000 | ((a & ~3u) + 4), rd(b[mi] + off + 4));
		int j = i;
		for (; j < m->parts && m->part[j].site == p->site && !m->part[j].key; j++) {
			const HgPart *q = &m->part[j];
			uint32_t at = g->at[q->site] + q->at, k = 0;
			if (at - base[mi] + q->n > n[mi] || (q->was && memcmp(b[mi] + (at - base[mi]), q->was, q->known))) return false;
			uint8_t now[256];
			memcpy(now, q->now, q->n);
			for (int x = 0; x < q->fixes; x++) {                 // calls to other functions: take over where the game's own calls go
				uint32_t from = g->at[q->site] + q->fix[x][1], o_ = from - base[mi], in = at + q->fix[x][0];
				if (o_ + 4 > n[mi]) return false;
				uint32_t h = rd(b[mi] + o_);
				if ((h & 0xF800F800) != 0xF800F000) return false;
				int32_t d = (int32_t)((h & 0x7FF) << 21) >> 9 | (h >> 16 & 0x7FF) << 1;
				d += (int32_t)(from - in);
				if (d < -0x400000 || d > 0x3FFFFE) return false;
				wr(now + q->fix[x][0], 0xF800F000 | ((uint32_t)d >> 12 & 0x7FF) | ((uint32_t)d >> 1 & 0x7FF) << 16);
			}
			if (at & 2) { put(o, 0x10000000 | at, now[0] | now[1] << 8); k = 2; }
			for (; k + 4 <= q->n; k += 4) put(o, at + k, rd(now + k));
			if (k < q->n) put(o, 0x10000000 | (at + k), now[k] | now[k + 1] << 8);
		}
		put(o, 0xD2000000, 0);
		i = j;
	}
	return o->n < 400;
}

static void inspect(const char *path)
{
	static const int MODULE[4] = { -1, 1, 2, 12 };
	FILE *f = fopen(path, "rb");
	if (!f) return;
	uint8_t h[512];
	if (fread(h, 1, 512, f) == 512 && !memcmp(h + 12, "IPK", 3)) {
		HgGame *g = &hg_game[hg_games++];
		memset(g, 0, sizeof *g);
		snprintf(g->path, sizeof g->path, "%s", path);
		memcpy(g->code, h + 12, 4);
		g->crc = crc32(h, 512);
		uint8_t *b[4]; uint32_t n[4] = { 0 }, base[4] = { 0 };
		g->readable = true;
		for (int i = 0; i < 4; i++) if (!(b[i] = module(f, h, MODULE[i], &n[i], &base[i]))) { g->readable = false; n[i] = 0; }
		for (int s = 0; s < HG_SITES; s++)
			for (int i = 0; i < 4; i++) if (HG_SITE[s].module == MODULE[i] && b[i]) {
				uint32_t at = find(b[i], n[i], &HG_SITE[s]);
				if (at) g->at[s] = base[i] + at - 1;
			}
		static Words w;
		for (int m = 0; m < HG_MODS; m++) {
			if (!(g->fits[m] = build(&w, &HG_MOD[m], g, b, n, base))) continue;
			if (!(g->code_of[m] = malloc(w.n * 4))) { g->fits[m] = false; continue; }
			memcpy(g->code_of[m], w.w, w.n * 4);
			g->words[m] = w.n;
		}
		for (int i = 0; i < 4; i++) free(b[i]);
	}
	fclose(f);
}

static void walk(const char *dir, int deep, void (*step)(void))
{
	DIR *d = opendir(dir);
	if (!d) return;
	if (step) step();
	char p[P];
	for (struct dirent *e; hg_games < HG_GAMES && (e = readdir(d));) {
		if (e->d_name[0] == '.') continue;
		size_t l = strlen(e->d_name);
		if (snprintf(p, P, "%s/%s", dir, e->d_name) >= P) continue;
		if (l > 4 && !strcasecmp(e->d_name + l - 4, ".nds")) { inspect(p); continue; }
		struct stat s;
#ifdef __3DS__
		bool sub = e->d_type == DT_DIR; (void)s;
#else
		bool sub = !stat(p, &s) && S_ISDIR(s.st_mode);
#endif
		if (sub && deep > 0 && strcasecmp(e->d_name, "Nintendo 3DS") && strcasecmp(e->d_name, "Nintendo DSi") && strcasecmp(e->d_name, "luma") && strcasecmp(e->d_name, "_nds"))
			walk(p, deep - 1, step);
	}
	closedir(d);
}

int hg_find(void (*step)(void))
{
	for (int i = 0; i < hg_games; i++) for (int m = 0; m < HG_MODS; m++) free(hg_game[i].code_of[m]);
	hg_games = 0;
	walk(fix_root, 5, step);
	return hg_games;
}

bool hg_fits(int m)
{
	for (int i = 0; i < hg_games; i++) if (!hg_game[i].fits[m]) return false;
	return hg_games > 0;
}

// ---------------------------------------------------------------- usrcheat.dat
// "R4 CheatCode", at 0x100 a list of { game code, CRC, offset, 0 } that ends with zeros, then one block per game:
// title, number of entries, 8 words, entries. An entry starts with its length in words, bit 24 = switched on;
// a folder with 0x10000000 + number of cheats in it.
typedef struct { uint8_t *b; uint32_t n, max; } Buf;
static bool need(Buf *o, uint32_t n)
{
	if (o->n + n <= o->max) return true;
	uint32_t m = (o->n + n) * 2;
	uint8_t *b = realloc(o->b, m);
	if (!b) return false;
	o->b = b; o->max = m;
	return true;
}
static bool add(Buf *o, const void *p, uint32_t n) { if (!need(o, n)) return false; memcpy(o->b + o->n, p, n); o->n += n; return true; }
static bool word(Buf *o, uint32_t v) { uint8_t b[4]; wr(b, v); return add(o, b, 4); }
static bool text(Buf *o, const char *a, const char *b)
{
	static const uint8_t z[4];
	return add(o, a, strlen(a) + 1) && (!b || add(o, b, strlen(b) + 1)) && add(o, z, (4 - o->n % 4) % 4);
}

typedef struct { const uint8_t *list, *end; uint32_t count, bytes; } Block;     // the entries of a game
static bool open_block(const uint8_t *b, uint32_t n, Block *k)
{
	const uint8_t *z = memchr(b, 0, n);
	if (!z) return false;
	uint32_t at = ((uint32_t)(z - b) + 4) & ~3u;
	if (at + 36 > n) return false;
	k->count = rd(b + at) & 0x0FFFFFFF;
	k->list = b + at + 36; k->end = b + n;
	k->bytes = 0;
	const uint8_t *p = k->list;
	uint32_t inside = 0;
	for (uint32_t i = 0; i < k->count; i++) {
		if (k->end - p < 4) return false;
		uint32_t v = rd(p);
		if (v >> 28 & 1 && !inside) {
			const uint8_t *q = memchr(p + 4, 0, k->end - p - 4), *r = q ? memchr(q + 1, 0, k->end - q - 1) : NULL;
			if (!r) return false;
			inside = v & 0xFFFFFF;
			p += ((r + 1 - p) + 3) & ~3;
		} else {
			uint32_t l = ((v & 0xFFFFFF) + 1) * 4;
			if (l > (uint32_t)(k->end - p)) return false;
			p += l;
			if (inside) inside--;
		}
	}
	k->bytes = p - k->list;
	return true;
}

// Copies the entries, without our own folder. Returns the number copied, -1 = no memory.
static int copy_foreign(Buf *o, const Block *k, int *on)
{
	const uint8_t *p = k->list;
	int n = 0;
	for (uint32_t i = 0; i < k->count;) {
		const uint8_t *from = p;
		uint32_t v = rd(p), in = 1, here = 1;
		bool ours = false;
		if (v >> 28 & 1) {
			const char *name = (const char *)p + 4;
			ours = !strcmp(name, FOLDER);
			uint32_t a = 4 + strlen(name) + 1;
			a += strlen((const char *)p + a) + 1;
			p += (a + 3) & ~3u;
			in = v & 0xFFFFFF; here = in + 1;
		}
		if (i + here > k->count) return -1;
		for (uint32_t j = 0; j < in; j++) { v = rd(p); if (!ours && v >> 24 && on) ++*on; p += ((v & 0xFFFFFF) + 1) * 4; }
		if (!ours) { if (o && !add(o, from, p - from)) return -1; n += here; }
		i += here;
	}
	return n;
}

static bool our_folder(Buf *o, const HgGame *g, const bool *on)
{
	int n = 0;
	for (int m = 0; m < HG_MODS; m++) n += g->fits[m];
	if (!word(o, 0x10000000 | n) || !text(o, FOLDER, "Choose these in the app Moonfix")) return false;
	for (int m = 0; m < HG_MODS; m++) {
		if (!g->fits[m]) continue;
		uint32_t start = o->n;
		if (!word(o, 0) || !text(o, HG_MOD[m].name, HG_MOD[m].help) || !word(o, g->words[m])) return false;
		for (int i = 0; i < g->words[m]; i++) if (!word(o, g->code_of[m][i])) return false;
		wr(o->b + start, ((o->n - start) / 4 - 1) | (on[m] ? 0x01000000 : 0));
	}
	return true;
}

typedef struct { uint32_t code, crc, at, size; bool ours; } Entry;
static Entry *table;
static int    entries;
static uint32_t data_at;                                       // where the first block starts

static HgResult read_table(FILE *f, uint32_t size)
{
	free(table); table = NULL; entries = 0;
	uint8_t h[256], e[16];
	if (fread(h, 1, 256, f) != 256 || memcmp(h, "R4 CheatCode", 12)) return HG_DAMAGED;
	int max = 0;
	uint32_t last = 0x110;
	for (;;) {
		if (fread(e, 1, 16, f) != 16) return HG_DAMAGED;
		uint32_t at = rd(e + 8);
		if (!at) break;
		if (at < last || at >= size) return HG_DAMAGED;             // the order of the blocks gives their length
		if (entries == max) {
			Entry *t = realloc(table, (max = max * 2 + 512) * sizeof *t);
			if (!t) return HG_WRITE;
			table = t;
		}
		table[entries++] = (Entry){ rd(e), rd(e + 4), at, 0, false };
		last = at + 1;
	}
	for (int i = 0; i < entries; i++) table[i].size = (i + 1 < entries ? table[i + 1].at : size) - table[i].at;
	data_at = 0x100 + 16 * (entries + 1);
	return entries && table[0].at < data_at ? HG_DAMAGED : HG_OK;
}
static const Entry *entry_of(const HgGame *g)
{
	for (int i = 0; i < entries; i++) if (table[i].code == rd((const uint8_t *)g->code) && table[i].crc == g->crc) return &table[i];
	return NULL;
}

static int foreign_in(const char *dir)
{
	char p[P];
	snprintf(p, P, "%s%s/usrcheat.dat", fix_root, dir);
	FILE *f = fopen(p, "rb");
	if (!f) return 0;
	fseek(f, 0, SEEK_END); uint32_t size = ftell(f); rewind(f);
	int on = 0;
	if (read_table(f, size) == HG_OK)
		for (int g = 0; g < hg_games; g++) {
			const Entry *e = entry_of(&hg_game[g]);
			uint8_t *b = e ? load(f, e->at, e->size) : NULL;
			Block k;
			if (b && open_block(b, e->size, &k)) copy_foreign(NULL, &k, &on);
			free(b);
		}
	fclose(f);
	return on;
}

int hg_foreign(void)
{
	const char *d[2];
	int n = folders(d), most = 0;
	for (int i = 0; i < n; i++) { int k = foreign_in(d[i]); if (k > most) most = k; }
	return most;
}

static HgResult save_in(const char *dir, const bool on[HG_MODS])
{
	static uint8_t buf[65536];
	char p[P], t[P], keep[P];
	snprintf(p, P, "%s%s", fix_root, dir); mkdir(p, 0777);
	snprintf(p, P, "%s%s/usrcheat.dat", fix_root, dir);
	snprintf(t, P, "%s%s/usrcheat.kvc", fix_root, dir);
	snprintf(keep, P, "%s%s/usrcheat_before_moonfix.dat", fix_root, dir);
	FILE *f = fopen(p, "rb"), *o = NULL;
	uint32_t size = 0;
	HgResult r = HG_OK;
	free(table); table = NULL; entries = 0;
	uint8_t head[256] = "R4 CheatCode";
	if (f) {
		fseek(f, 0, SEEK_END); size = ftell(f); rewind(f);
		if ((r = read_table(f, size)) != HG_OK) { fclose(f); return r; }
		rewind(f);
		if (fread(head, 1, 256, f) != 256) { fclose(f); return HG_DAMAGED; }
	} else { head[13] = 1; head[0x4C] = 0x55; head[0x4D] = 0x73; head[0x4E] = 0x41; head[0x4F] = 0x59; }      // UTF-8, like other databases

	// the new blocks of our games
	Buf nb[HG_GAMES]; memset(nb, 0, sizeof nb);
	int fresh = 0;
	r = HG_WRITE;
	for (int g = 0; g < hg_games; g++) {
		const HgGame *G = &hg_game[g];
		bool twin = false;                                     // the same game twice on the card: one entry
		for (int i = 0; i < g; i++) twin |= hg_game[i].crc == G->crc && !memcmp(hg_game[i].code, G->code, 4);
		if (twin) continue;
		const Entry *e = entry_of(G);
		uint8_t *old = NULL;
		Block k = { 0 };
		Buf rest = { 0 };
		int others = 0;
		if (e) {
			if (!(old = load(f, e->at, e->size))) goto out;
			if (!open_block(old, e->size, &k)) { free(old); r = HG_DAMAGED; goto out; }
			((Entry *)e)->ours = true;
			others = copy_foreign(&rest, &k, NULL);
		}
		int mine = 0;
		for (int m = 0; m < HG_MODS; m++) mine += G->fits[m];
		static const uint8_t zero[32];
		bool ok = others >= 0 && text(&nb[g], old ? (const char *)old : "Pokemon HeartGold", NULL)
		       && word(&nb[g], (old ? rd(k.list - 36) & 0xF0000000 : 0xF0000000) | (others + mine + 1))
		       && add(&nb[g], old ? k.list - 32 : zero, 32)
		       && our_folder(&nb[g], G, on) && (!rest.n || add(&nb[g], rest.b, rest.n));
		free(rest.b); free(old);
		if (!ok) goto out;
		fresh++;
	}

	o = fopen(t, "wb");
	if (!o) goto out;
	int stay = 0;
	for (int i = 0; i < entries; i++) stay += !table[i].ours;
	bool ok = fwrite(head, 1, 256, o) == 256;
	uint32_t at = 0x100 + 16 * (stay + fresh + 1);
	uint8_t e[16];
	for (int i = 0; i < entries; i++) if (!table[i].ours) {
		wr(e, table[i].code); wr(e + 4, table[i].crc); wr(e + 8, at); wr(e + 12, 0);
		ok = ok && fwrite(e, 1, 16, o) == 16;
		at += table[i].size;
	}
	uint32_t pad = (4 - at % 4) % 4;                             // the last foreign block may end anywhere
	at += pad;
	for (int g = 0; g < hg_games; g++) if (nb[g].n) {
		memcpy(e, hg_game[g].code, 4); wr(e + 4, hg_game[g].crc); wr(e + 8, at); wr(e + 12, 0);
		ok = ok && fwrite(e, 1, 16, o) == 16;
		at += nb[g].n;
	}
	memset(e, 0, 16);
	ok = ok && fwrite(e, 1, 16, o) == 16;
	for (int i = 0; ok && i < entries; i++) if (!table[i].ours) {
		ok = !fseek(f, table[i].at, SEEK_SET);
		for (uint32_t n = table[i].size; ok && n;) {
			uint32_t c = n < sizeof buf ? n : sizeof buf;
			ok = fread(buf, 1, c, f) == c && fwrite(buf, 1, c, o) == c;
			n -= c;
		}
	}
	ok = ok && fwrite(e, 1, pad, o) == pad;
	for (int g = 0; g < hg_games; g++) if (nb[g].n) ok = ok && fwrite(nb[g].b, 1, nb[g].n, o) == nb[g].n;
	if (fclose(o)) ok = false;
	o = NULL;
	struct stat s;
	if (!ok || stat(t, &s) || (uint32_t)s.st_size != at) { remove(t); goto out; }
	if (f) { fclose(f); f = NULL; }
	if (size && stat(keep, &s)) { if (rename(p, keep)) { remove(t); goto out; } }        // the first time: keep the original
	else remove(p);
	if (rename(t, p)) goto out;
	r = HG_OK;
out:
	if (o) fclose(o);
	if (f) fclose(f);
	for (int g = 0; g < HG_GAMES; g++) free(nb[g].b);
	return r;
}

HgResult hg_save(const bool on[HG_MODS])
{
	const char *d[2];
	int n = folders(d);
	if (!hg_games || !n) return HG_NO_GAME;
	HgResult r = HG_OK;
	for (int i = 0; i < n && r == HG_OK; i++) r = save_in(d[i], on);
	return r;
}
