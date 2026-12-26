// Fast level-ups on a PC, with Pokemon made here and values from the published games.
#include "../plugin/levels.h"
#include <stdio.h>
#include <stdlib.h>
using namespace Levels;
#define CHECK(x) do { if (!(x)) { printf("FAILED line %d: %s\n", __LINE__, #x); exit(1); } n_++; } while (0)
static int n_;
static Mon Make(int species, int form, int level, int nature, const int (&iv)[6], const int (&ev)[6], uint32_t key)
{
	Mon m; memset(&m, 0, sizeof m);
	P32(m.d, key); P16(m.d + 8, species); m.d[0x1C] = nature; m.d[0x1D] = form << 3;
	uint32_t v = 0; for (int i = 0; i < 6; i++) { v |= iv[i] << 5 * i; m.d[0x1E + i] = ev[i]; } P32(m.d + 0x74, v);
	m.row = Find(species, form);
	P32(m.d + 0x10, DEXEXP[m.row->growth][level]); m.v[4] = level;
	for (int i = 0; i < 6; i++) P16(m.v + 10 + 2 * i, Value(m, i, level));
	P16(m.v + 8, G16(m.v + 10));
	return m;
}
static int V(const Mon &m, int i) { return G16(m.v + 10 + 2 * i); }
static uint8_t P[6 * STEP];
static bool run(Watch &w, uint32_t f, int ticks) { bool r = false; for (int i = 0; i < ticks; i++) r |= w.Tick(P, false, f); return r; }
static void gain(int slot, uint32_t e) { Mon m; CHECK(Read(P + slot * STEP, m) == GOOD); Raise(m, Exp(m) + e); Write(P + slot * STEP, m); }
int main()
{
	static const int best[6] = { 31, 31, 31, 31, 31, 31 }, none[6] = {}, iv1[6] = { 24, 12, 30, 5, 16, 23 }, ev1[6] = { 74, 190, 91, 23, 48, 84 };
	// The example on Bulbapedia's page about statistics: Garchomp, level 78, Adamant: 289, 278, 193, 171, 135, 171 (Speed is last there)
	Mon g = Make(445, 0, 78, 3, iv1, ev1, 0x12345678);
	(void)g;
	static const int giv[6] = { 24, 12, 30, 5, 16, 23 }, gev[6] = { 74, 190, 91, 23, 48, 84 };
	g = Make(445, 0, 78, 3, giv, gev, 0x12345678);
	CHECK(V(g, 0) == 289 && V(g, 1) == 278 && V(g, 2) == 193 && V(g, 3) == 171 && V(g, 4) == 135 && V(g, 5) == 171);
	CHECK(V(Make(292, 0, 50, 0, best, none, 1), 0) == 1);
	Mon a = Make(681, 0, 100, 0, best, none, 1); CHECK(V(a, 2) == 336 && V(a, 1) == 136);       // Aegislash before its values were lowered
	// all 24 orders: written and read back
	for (uint32_t k = 0; k < 32; k++)
	{
		Mon m = Make(25, 0, 20, 5, iv1, ev1, k << 13 | 0xA0000123), r; for (int i = 0; i < 4; i++) P16(m.d + 0x5A + 2 * i, 10 + i);
		memset(P, 0x55, sizeof P); Write(P, m);
		CHECK(P[STORED] == 0x55 && P[LIVE - 1] == 0x55 && P[LIVE + LIVELEN] == 0x55);
		CHECK(Read(P, r) == GOOD); P16(m.d + 6, G16(r.d + 6)); CHECK(!memcmp(r.d, m.d, STORED) && !memcmp(r.v, m.v, LIVELEN));
		P[100] ^= 1; CHECK(Read(P, r) == BUSY);
		m.v[4]++; Write(P, m); CHECK(Read(P, r) == STRANGE); m.v[4]--; P16(m.v + 12, 300); Write(P, m); CHECK(Read(P, r) == STRANGE);
	}
	// a battle: Pikachu level 5 -> gains 30, Magikarp level 5 -> gains 20, Garchomp fainted, an egg, two empty places
	memset(P, 0, sizeof P);
	Mon pi = Make(172, 0, 5, 0, best, none, 0x11112000), ka = Make(129, 0, 5, 0, best, none, 0x22224000), eg = Make(133, 0, 1, 0, best, none, 0x33336000);
	pi = Make(778, 0, 5, 0, best, none, 0x11112000);              // Mimikyu: does not evolve
	P16(pi.d + 0x5A, 10); P16(pi.d + 0x5C, 45); P16(g.v + 8, 0); P32(eg.d + 0x74, G32(eg.d + 0x74) | 1u << 30);
	Write(P, pi); Write(P + STEP, ka); Write(P + 2 * STEP, g); Write(P + 3 * STEP, eg);
	Watch w; w.Reset(); CHECK(!run(w, 1000, 5) && w.seen);
	const uint32_t e0 = Exp(pi), k0 = Exp(ka), g0 = Exp(g);
	for (int i = 0; i < 9; i++) CHECK(!w.Tick(P, true, 1000));
	gain(0, 30); gain(1, 20); gain(2, 10); gain(3, 5);
	CHECK(!run(w, 1000, 5)); Mon r; CHECK(Read(P, r) == GOOD && Exp(r) == e0 + 30);                  // not yet
	CHECK(run(w, 1000, 6) && w.count == 3);
	CHECK(Read(P, r) == GOOD && Exp(r) == e0 + 30000 && Level(r) == LevelOf(r.row->growth, e0 + 30000) && Level(r) == 31);
	for (int i = 0; i < 6; i++) CHECK(V(r, i) == V(Make(778, 0, 31, 0, best, none, 1), i));
	CHECK(G16(r.v + 8) == V(r, 0));                                                                  // was healthy, stays healthy
	uint16_t mv[40]; uint8_t lv[40]; int c = NewMoves(r, w.done[0].from, mv, lv, 40);
	printf("  Mimikyu %d -> %d learns:", w.done[0].from, Level(r)); for (int i = 0; i < c; i++) printf(" %s (%d)", MOVENAME[0][mv[i]], lv[i]); puts("");
	CHECK(c > 2); for (int i = 1; i < c; i++) CHECK(lv[i] >= lv[i - 1]);
	CHECK(Free(r) == 2); Teach(r, 2, mv[0]); Write(P, r); Mon q; CHECK(Read(P, q) == GOOD && Move(q, 2) == mv[0] && q.d[0x64] == MOVEPP[mv[0]] && NewMoves(q, 5, mv, lv, 40) == c - 1);
	CHECK(Read(P + STEP, r) == GOOD && w.done[1].waits && Exp(r) == DEXEXP[0][Level(r) + 1] - 1 && Exp(r) >= k0 + 20000 && Level(r) >= 20);   // Magikarp waits for its next battle
	printf("  Magikarp %d -> %d, evolves after the next battle\n", w.done[1].from, Level(r));
	CHECK(Read(P + 2 * STEP, r) == GOOD && Exp(r) == g0 + 10000 && G16(r.v + 8) == 0);               // fainted stays fainted
	CHECK(Read(P + 3 * STEP, r) == GOOD && Exp(r) == 5);                                             // eggs get nothing
	w.count = 0; CHECK(!run(w, 1000, 30)); CHECK(Read(P, r) == GOOD && Exp(r) == e0 + 30000);         // only once
	gain(0, 500); CHECK(!run(w, 1000, 30)); CHECK(Read(P, r) == GOOD && Exp(r) == e0 + 30500);        // a candy without a battle: not multiplied
	// next battle: Magikarp's one point brings the level, then it is at most one point before 100
	w.Tick(P, true, 1000); gain(1, 40000); CHECK(run(w, 1000, 11)); CHECK(Read(P + STEP, r) == GOOD && Level(r) == 99 && Exp(r) == DEXEXP[0][100] - 1);
	w.count = 0; w.Tick(P, true, 1000); gain(1, 1); CHECK(!run(w, 1000, 30) || w.count); CHECK(Read(P + STEP, r) == GOOD && Level(r) == 100);
	// the game writes the old party back after us: given again
	w.Reset(); run(w, 100, 3); uint8_t old[STEP]; w.Tick(P, true, 100); gain(0, 100); memcpy(old, P, STEP);
	bool did = false; for (int i = 0; i < 40 && !did; i++) { did = w.Tick(P, false, 100); if (i == 7) memcpy(P, old, STEP); }
	CHECK(did && Read(P, r) == GOOD && Exp(r) == w.done[0].exp && w.tries == 1);
	// moved to another place in the party, one put in the box, one caught
	w.Reset(); run(w, 10, 2); w.Tick(P, true, 10); gain(0, 100); uint8_t t[STEP]; memcpy(t, P, STEP); memcpy(P, P + 2 * STEP, STEP); memcpy(P + 2 * STEP, t, STEP); memset(P + STEP, 0, STEP);
	Read(P + 2 * STEP, r); uint32_t before = Exp(r); CHECK(run(w, 10, 11) && w.count == 1); Read(P + 2 * STEP, r); CHECK(Exp(r) == before + 900);
	// a place that cannot be read: for ten seconds nothing is written, later the others get theirs and that place stays as it is
	for (int k = 0; k < 3; k++)
	{
		w.Reset(); run(w, 10, 2); w.Tick(P, true, 10); gain(0, 100); const int at = k == 0 ? 2 : k == 1 ? 4 : 5; uint8_t keep[STEP], c2[sizeof P]; memcpy(keep, P + at * STEP, STEP);
		if (k == 0) P[STEP * 2 + 50] ^= 4; else if (k == 1) memset(P + 4 * STEP, 0x77, STEP); else P[STEP * 5] = 1;
		memcpy(c2, P, sizeof P); CHECK(!run(w, 10, 20) && !memcmp(c2, P, sizeof P));
		CHECK(run(w, 10, 40) && w.count == 1 && !memcmp(c2 + at * STEP, P + at * STEP, STEP));
		memcpy(P + at * STEP, keep, STEP);
	}
	// values that no Pokemon can have: that one is never written
	{ Mon z; w.Reset(); run(w, 10, 2); w.Tick(P, true, 10); gain(0, 100); Read(P, z); P16(z.v + 12, 900); Write(P, z); uint8_t c2[sizeof P]; memcpy(c2, P, sizeof P); CHECK(!run(w, 10, 60) && !memcmp(c2, P, sizeof P)); }
	// every species and form, every level: the check accepts it, and no level list runs over
	int most = 0; const char *who = "";
	for (const DexRow &x : DEX) for (int l = 1; l <= 100; l += 9) { Mon m = Make(x.species, x.form, l, l % 25, iv1, ev1, x.species * 7919u + l); Write(P, m); CHECK(Read(P, r) == GOOD); int k = NewMoves(r, 1, mv, lv, 40); if (k > most) most = k; CHECK(k < 40); for (int i = 0; i < k; i++) CHECK(MOVENAME[0][mv[i]] && MOVENAME[2][mv[i]] && MOVEPP[mv[i]]); }
	(void)who; printf("levels: %d checks passed, at most %d new moves at once\n", n_, most);
	return 0;
}
