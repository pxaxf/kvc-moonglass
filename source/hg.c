#include "hg.h"
#include "fix.h"
#include "../dsmenu/menu7.h"
#include "../dsmenu/menu7.bin.h"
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

// ---------------------------------------------------------------- the changes of a mod
#define WORDS 1200
typedef struct { uint32_t w[WORDS]; int n; } Words;
static void put(Words *o, uint32_t v) { if (o->n < WORDS) o->w[o->n] = v; o->n++; }

static const int MODULE[4] = { -1, 1, 2, 12 };
typedef struct { uint8_t *b; uint32_t n, base; } Part;               // a module as it lies in the DS's memory

static bool changed(const HgGame *g, uint32_t a, int module)         // does any mod write to one of these 8 bytes?
{
	for (int m = 0; m < HG_MODS; m++) for (int i = 0; i < HG_MOD[m].parts; i++) {
		const HgPart *p = &HG_MOD[m].part[i];
		if (HG_SITE[p->site].module != module || !g->at[p->site]) continue;
		uint32_t at = g->at[p->site] + p->at;
		if (at < a + 8 && a < at + p->n) return true;
	}
	return false;
}
// Overlays take turns in the same memory. Two words that no mod changes, close to the changes, tell which one is there.
// shared: only where another overlay lies too. The end of a long one stays in memory after it was left, its start does not.
static uint32_t witness(const HgGame *g, const Part *part, int mi, uint32_t near, bool shared)
{
	for (int d = 0; d < 256; d++) {
		uint32_t a = (near & ~3u) + (d & 1 ? -4 * ((d + 1) / 2) : 4 * (d / 2));
		if (a < part[mi].base || a - part[mi].base + 8 > part[mi].n || changed(g, a, MODULE[mi])) continue;
		uint32_t x = rd(part[mi].b + (a - part[mi].base)), y = rd(part[mi].b + (a - part[mi].base) + 4);
		if (x == y || !x || !y || !~x || !~y) continue;
		bool other = false, over = false;
		for (int k = 0; k < 4 && !other; k++)
			if (k != mi && part[k].b && a >= part[k].base && a - part[k].base + 8 <= part[k].n) { over = true; other = rd(part[k].b + (a - part[k].base)) == x; }
		if (!other && (over || !shared)) return a;
	}
	return 0;
}

// The format is described in dsmenu/menu7.h. Both versions, original and new, so that the game can switch back and forth.
static bool build(Words *o, const HgMod *m, const HgGame *g, const Part part[4])
{
	o->n = 0;
	for (int i = 0; i < m->parts;) {
		const HgPart *p = &m->part[i];
		const HgSite *s = &HG_SITE[p->site];
		if (!g->at[p->site]) return false;
		int mi = 0;
		while (MODULE[mi] != s->module) mi++;
		const Part *M = &part[mi];
		bool late = m->combo >> 7;
		uint32_t w = witness(g, part, mi, late ? M->base + 0x200 : g->at[p->site] + p->at, late);
		if (!w) return false;
		put(o, w); put(o, rd(M->b + (w - M->base))); put(o, rd(M->b + (w - M->base) + 4));
		int head = o->n, count = 0, j = i;
		put(o, 0);
		while (j < m->parts && m->part[j].site == p->site && m->part[j].key == p->key) {
			static uint8_t was[1024], now[1024];
			uint32_t from = g->at[p->site] + m->part[j].at, n = 0;
			for (; j < m->parts && m->part[j].site == p->site && m->part[j].key == p->key; j++) {
				const HgPart *q = &m->part[j];
				uint32_t at = g->at[q->site] + q->at, gap = at - from - n;
				if (n && (at < from + n || gap > 4)) break;           // small gaps are filled, that is shorter than a new head
				if (at - M->base + q->n > M->n || n + gap + q->n > sizeof now) return false;
				const uint8_t *here = M->b + (at - M->base);
				if (q->was && memcmp(here, q->was, q->known)) return false;
				memcpy(was + n, here - gap, gap + q->n); memcpy(now + n, here - gap, gap); n += gap;
				memcpy(now + n, q->now, q->n);
				for (int x = 0; x < q->fixes; x++) {                 // calls to other functions: take over where the game's own calls go
					uint32_t call = g->at[q->site] + q->fix[x][1], in = at + q->fix[x][0];
					if (call - M->base + 4 > M->n) return false;
					uint32_t h = rd(M->b + (call - M->base));
					if ((h & 0xF800F800) != 0xF800F000) return false;
					int32_t d = (int32_t)((h & 0x7FF) << 21) >> 9 | (h >> 16 & 0x7FF) << 1;
					d += (int32_t)(call - in);
					if (d < -0x400000 || d > 0x3FFFFE) return false;
					wr(now + n + q->fix[x][0], 0xF800F000 | ((uint32_t)d >> 12 & 0x7FF) | ((uint32_t)d >> 1 & 0x7FF) << 16);
				}
				n += q->n;
			}
			if (n & 1 || from & 1) return false;
			uint8_t both[2048];
			memcpy(both, was, n); memcpy(both + n, now, n);
			put(o, from); put(o, n / 2);
			for (uint32_t k = 0; k < 2 * n; k += 4) put(o, rd(both + k));
			count++;
		}
		if (o->n > WORDS) return false;
		o->w[head] = count | (uint32_t)p->key << 16;
		i = j;
	}
	return o->n < WORDS;
}

static void inspect(const char *path)
{
	FILE *f = fopen(path, "rb");
	if (!f) return;
	uint8_t h[512];
	if (fread(h, 1, 512, f) == 512 && !memcmp(h + 12, "IPK", 3)) {
		HgGame *g = &hg_game[hg_games++];
		memset(g, 0, sizeof *g);
		snprintf(g->path, sizeof g->path, "%s", path);
		memcpy(g->code, h + 12, 4);
		g->crc = crc32(h, 512);
		Part part[4]; memset(part, 0, sizeof part);
		g->readable = true;
		for (int i = 0; i < 4; i++) if (!(part[i].b = module(f, h, MODULE[i], &part[i].n, &part[i].base))) { g->readable = false; part[i].n = 0; }
		for (int s = 0; s < HG_SITES; s++)
			for (int i = 0; i < 4; i++) if (HG_SITE[s].module == MODULE[i] && part[i].b) {
				uint32_t at = find(part[i].b, part[i].n, &HG_SITE[s]);
				if (at) g->at[s] = part[i].base + at - 1;
			}
		static Words w;
		for (int m = 0; m < HG_MODS; m++) {
			if (!(g->fits[m] = build(&w, &HG_MOD[m], g, part))) continue;
			if (!(g->code_of[m] = malloc(w.n * 4))) { g->fits[m] = false; continue; }
			memcpy(g->code_of[m], w.w, w.n * 4);
			g->words[m] = w.n;
		}
		for (int i = 0; i < 4; i++) free(part[i].b);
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

// One code for everything: the table of the mods, their changes and the switcher (dsmenu). Returns bytes, 0 = no memory.
static uint32_t menu(Buf *o, const HgGame *g, const bool *on)
{
	uint32_t start = o->n;
	MenuTable h = { .magic = MENU_MAGIC };
	for (int m = 0; m < HG_MODS; m++) h.count += g->fits[m];
	uint32_t at = sizeof h + h.count * sizeof(MenuEntry);
	if (!word(o, 0xC2000000) || !word(o, 0) || !add(o, &h, sizeof h)) return 0;
	for (int m = 0; m < HG_MODS; m++) if (g->fits[m]) {
		MenuEntry e = { .want = on[m], .kept = on[m], .now = on[m], .group = HG_MOD[m].group, .combo = HG_MOD[m].combo, .at = at };
		if (e.group) {                                       // the button belongs to the one that is ticked
			int to = -1, of = 0;
			for (int k = 0; k < HG_MODS; k++) if (HG_MOD[k].group == e.group) {
				if (HG_MOD[k].combo) { of = HG_MOD[k].combo; if (to < 0) to = k; }
				if (on[k] && g->fits[k]) to = k;
			}
			e.combo = to == m ? of : 0;
		}
		snprintf(e.name, sizeof e.name, "%s", HG_MOD[m].name);
		if (!add(o, &e, sizeof e)) return 0;
		at += g->words[m] * 4 + 4;
	}
	for (int m = 0; m < HG_MODS; m++) if (g->fits[m]) {
		if (!add(o, g->code_of[m], g->words[m] * 4) || !word(o, ~0u)) return 0;
	}
	uint32_t table = start + 8, prog = o->n - table;
	if (!add(o, MENU7, sizeof MENU7) || ((o->n - start) & 7 && !word(o, 0))) return 0;
	wr(o->b + table + prog + MENU7_DISTANCE, prog);
	wr(o->b + table, 0xEA000000 | (prog - 8) / 4);               // a jump over the table
	wr(o->b + start + 4, o->n - table);
	return o->n - start;
}
uint32_t hg_size(const HgGame *g)
{
	Buf b = { 0 };
	bool on[HG_MODS] = { false };
	uint32_t n = menu(&b, g, on);
	free(b.b);
	return n;
}

static bool our_folder(Buf *o, const HgGame *g, const bool *on)
{
	if (!word(o, 0x10000001) || !text(o, FOLDER, "Made by the app Moonfix")) return false;
	uint32_t start = o->n;
	if (!word(o, 0) || !text(o, "Mod menu", "Leave this on. Choose the mods in Moonfix, or while you play: hold L and R, then press a button.")) return false;
	uint32_t size = o->n;
	if (!word(o, 0)) return false;
	uint32_t n = menu(o, g, on);
	if (!n) return false;
	wr(o->b + size, n / 4);
	wr(o->b + start, ((o->n - start) / 4 - 1) | 0x01000000);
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
		static const uint8_t zero[32];
		bool ok = others >= 0 && text(&nb[g], old ? (const char *)old : "Pokemon HeartGold", NULL)
		       && word(&nb[g], (old ? rd(k.list - 36) & 0xF0000000 : 0xF0000000) | (others + 2))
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

// ---------------------------------------------------------------- the "Mods" page in the game
#define BOOT  "/_nds/nds-bootstrap-nightly.nds"
#define KEPT  "/_nds/nds-bootstrap-nightly_before_moonfix.nds"
#define NOTE  "/_nds/nds-bootstrap-nightly.moonfix.txt"
static const uint8_t BOOT_SHA[32] = { 0x5f,0xd9,0x2b,0x85,0xb9,0x33,0x51,0x5e,0xd2,0xfa,0x45,0xf0,0x83,0x3c,0x48,0xc2,
                                      0x90,0xb7,0x1b,0x49,0x3b,0x14,0x52,0xc6,0x89,0x5b,0x47,0x33,0xd4,0xb4,0x8d,0x57 };
static void hex(char out[65], const uint8_t s[32]) { for (int i = 0; i < 32; i++) sprintf(out + 2 * i, "%02x", s[i]); }
static bool ours(const uint8_t s[32])                          // put there by this or an earlier Moonfix?
{
	if (!memcmp(s, BOOT_SHA, 32)) return true;
	char p[P], h[65], l[128] = "";
	snprintf(p, P, "%s" NOTE, fix_root);
	FILE *f = fopen(p, "r");
	if (!f) return false;
	if (!fgets(l, sizeof l, f)) *l = 0;
	fclose(f);
	hex(h, s);
	return !strncmp(l, h, 64);
}

// The settings of a game in TWiLight Menu++ or of its icon: which nds-bootstrap. -1 = as set for all, 0 = release, 1 = nightly.
static const char *const SETTINGS[2] = { "/_nds/TWiLightMenu/gamesettings", FORWARD "/gamesettings" };
static bool front(int i) { return i ? hg_icons_there() : hg_menu_there(); }
#define KEYWORD "BOOTSTRAP_FILE"
static char *settings(const char *path, char **at)             // the text, *at = the line with our key or NULL
{
	*at = NULL;
	FILE *f = fopen(path, "rb");
	if (!f) return NULL;
	char *b = calloc(1, 65537);
	size_t n = b ? fread(b, 1, 65536, f) : 0;
	fclose(f);
	if (!b || n == 65536) { free(b); return NULL; }
	for (char *l = b; l && *l; l = strchr(l, '\n') ? strchr(l, '\n') + 1 : NULL) {
		char *k = l + strspn(l, " \t"), *e = k + strlen(KEYWORD);
		if (!strncmp(k, KEYWORD, strlen(KEYWORD)) && e[strspn(e, " \t")] == '=') { *at = l; break; }
	}
	return b;
}
static void settings_of(char p[P], int i, const HgGame *g) { if (snprintf(p, P, "%s%s/%s.ini", fix_root, SETTINGS[i], strrchr(g->path, '/') + 1) >= P) *p = 0; }
static bool use(int i, const HgGame *g, int value)
{
	char p[P], t[P + 8], *at, dir[P];
	settings_of(p, i, g);
	if (!*p) return false;
	struct stat s;
	bool there = !stat(p, &s);
	if (!there && value < 0) return true;
	char *b = settings(p, &at);
	if (there && !b) return false;
	snprintf(dir, P, "%s%s", fix_root, SETTINGS[i]); mkdir(dir, 0777);
	snprintf(t, sizeof t, "%s.kvc", p);
	FILE *o = fopen(t, "wb");
	if (!o) { free(b); return false; }
	const char *rest = b ? b : "";
	if (at) {
		fwrite(b, 1, at - b, o);
		rest = at + strcspn(at, "\n"); if (*rest) rest++;
	} else {
		const char *h = b ? strstr(b, "[GAMESETTINGS]") : NULL;
		if (h) { h += strcspn(h, "\n"); if (*h) h++; fwrite(b, 1, h - b, o); if (h[-1] != '\n') fputc('\n', o); rest = h; }
		else fputs("[GAMESETTINGS]\n", o);
	}
	fprintf(o, KEYWORD " = %d\n%s", value, rest);
	bool ok = !ferror(o);
	if (fclose(o)) ok = false;
	free(b);
	if (!ok) { remove(t); return false; }
	remove(p);
	return !rename(t, p);
}

bool hg_page_on(void)
{
	char p[P];
	uint8_t s[32];
	snprintf(p, P, "%s" BOOT, fix_root);
	if (!sha256_file(p, s) || memcmp(s, BOOT_SHA, 32)) return false;
	for (int i = 0; i < 2; i++) if (front(i)) for (int g = 0; g < hg_games; g++) {
		char *at, *b;
		settings_of(p, i, &hg_game[g]);
		b = settings(p, &at);
		bool on = at && atoi(strchr(at, '=') + 1) == 1;
		free(b);
		if (!on) return false;
	}
	return hg_games > 0;
}

bool hg_page_set(bool on, const char *src)
{
	char p[P], keep[P], note[P], h[65];
	uint8_t s[32];
	struct stat st;
	snprintf(p, P, "%s" BOOT, fix_root); snprintf(keep, P, "%s" KEPT, fix_root); snprintf(note, P, "%s" NOTE, fix_root);
	bool there = !stat(p, &st), mine = there && sha256_file(p, s) && ours(s);
	bool ok = true;
	if (on) {
		if (there && !mine) { remove(keep); if (rename(p, keep)) return false; }          // somebody else's nightly: set aside
		if (!mine || memcmp(s, BOOT_SHA, 32)) {
			if (!checked_copy(src, p, BOOT_SHA)) { if (there && !mine) rename(keep, p); return false; }
		}
		FILE *f = fopen(note, "w");
		if (f) { hex(h, BOOT_SHA); fprintf(f, "%s\nnds-bootstrap-nightly.nds was put here by KvC Moonfix: nds-bootstrap 2.9.1 with a \"Mods\" page.\nSwitch it off in Moonfix, HeartGold, \"Mods menu in the game\".\n", h); fclose(f); }
	}
	for (int i = 0; i < 2; i++) if (front(i)) for (int g = 0; g < hg_games; g++) ok &= (on || mine) ? use(i, &hg_game[g], on ? 1 : -1) : true;
	if (!on && mine && ok) {
		remove(p); remove(note);
		if (!stat(keep, &st)) ok = !rename(keep, p);
	}
	return ok;
}
