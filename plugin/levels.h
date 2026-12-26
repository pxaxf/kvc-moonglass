// "Fast level-ups": gives the multiplied experience after the battle, all levels in one step.
// Plain C++ without the framework, so that it is tested on a PC (tests/levels_test.cpp).
//
// The game keeps the party at PARTY, 0x1E4 bytes per Pokemon: the stored form (0xE8 bytes, encrypted), and 0x70 bytes
// further on level, HP and values (encrypted the same way). Nothing is written unless everything read there makes
// sense: checksum, species, the level that belongs to the experience, and values this Pokemon can have.
#pragma once
#include <stdint.h>
#include <string.h>
#include "dex.h"

namespace Levels
{
	enum : uint32_t { PARTY = 0x33F7FA44, STEP = 0x1E4, LIVE = 0x158 };
	enum : int { STORED = 0xE8, LIVELEN = 0x1C };
	enum State { EMPTY, BUSY, STRANGE, GOOD };          // BUSY: not readable now (the game is working on it)
	struct Mon { uint8_t d[STORED], v[LIVELEN]; const DexRow *row; };

	static inline uint16_t G16(const uint8_t *p) { return p[0] | p[1] << 8; }
	static inline uint32_t G32(const uint8_t *p) { return G16(p) | (uint32_t)G16(p + 2) << 16; }
	static inline void P16(uint8_t *p, uint32_t v) { p[0] = v; p[1] = v >> 8; }
	static inline void P32(uint8_t *p, uint32_t v) { P16(p, v); P16(p + 2, v >> 16); }
	static inline uint32_t Key(const Mon &m) { return G32(m.d); }
	static inline uint32_t Exp(const Mon &m) { return G32(m.d + 0x10); }
	static inline int Level(const Mon &m) { return m.v[4]; }
	static inline int Move(const Mon &m, int i) { return G16(m.d + 0x5A + 2 * i); }

	static void Crypt(uint8_t *p, int n, uint32_t seed)
	{
		for (int i = 0; i < n; i += 2) { seed = seed * 0x41C64E6D + 0x6073; P16(p + i, G16(p + i) ^ seed >> 16); }
	}
	// The four blocks A B C D lie in one of 24 orders. ORDER[k][i] = the place where block i lies.
	static const uint8_t ORDER[24][4] = {
		{0,1,2,3},{0,1,3,2},{0,2,1,3},{0,3,1,2},{0,2,3,1},{0,3,2,1},{1,0,2,3},{1,0,3,2},{2,0,1,3},{3,0,1,2},{2,0,3,1},{3,0,2,1},
		{1,2,0,3},{1,3,0,2},{2,1,0,3},{3,1,0,2},{2,3,0,1},{3,2,0,1},{1,2,3,0},{1,3,2,0},{2,1,3,0},{3,1,2,0},{2,3,1,0},{3,2,1,0} };
	static void Order(uint8_t *d, bool apart)
	{
		uint8_t t[224];
		const uint8_t *o = ORDER[(G32(d) >> 13 & 31) % 24];
		memcpy(t, d + 8, 224);
		for (int i = 0; i < 4; i++) memcpy(d + 8 + 56 * (apart ? o[i] : i), t + 56 * (apart ? i : o[i]), 56);
	}
	static uint16_t Sum(const uint8_t *d) { uint16_t s = 0; for (int i = 8; i < STORED; i += 2) s += G16(d + i); return s; }

	static int LevelOf(int growth, uint32_t exp) { int l = 1; while (l < 100 && exp >= DEXEXP[growth][l + 1]) l++; return l; }
	static const DexRow *Find(int species, int form)
	{
		const DexRow *r = nullptr;
		for (const DexRow &x : DEX) if (x.species == species && (!x.form || x.form == form)) r = &x;
		return r;
	}
	// i: HP, Attack, Defence, Speed, Special Attack, Special Defence, as in the game's data
	static int Value(const Mon &m, int i, int level, int iv, int ev)
	{
		const int b = m.row->base[i], n = m.d[0x1C];
		if (!i) return m.row->species == 292 ? 1 : (2 * b + iv + ev / 4) * level / 100 + level + 10;
		int v = (2 * b + iv + ev / 4) * level / 100 + 5;
		if (n / 5 != n % 5) { if (n / 5 == i - 1) v = v * 110 / 100; if (n % 5 == i - 1) v = v * 90 / 100; }
		return v;
	}
	static int Iv(const Mon &m, int i)
	{
		static const uint8_t trained[6] = { 0, 1, 2, 5, 3, 4 };          // Hyper Training counts as 31
		return m.d[0xDE] >> trained[i] & 1 ? 31 : G32(m.d + 0x74) >> (5 * i) & 31;
	}
	static int Value(const Mon &m, int i, int level) { return Value(m, i, level, Iv(m, i), m.d[0x1E + i]); }

	static State Read(const uint8_t *slot, Mon &m)
	{
		memcpy(m.d, slot, STORED); memcpy(m.v, slot + LIVE, LIVELEN);
		m.row = nullptr;
		if (!Key(m) && !G16(m.d + 6)) return EMPTY;
		const uint32_t seed = Key(m);
		Crypt(m.d + 8, 224, seed); Order(m.d, false); Crypt(m.v, LIVELEN, seed);
		if (G16(m.d + 4) || Sum(m.d) != G16(m.d + 6)) return BUSY;
		const int species = G16(m.d + 8);
		if (!species) return EMPTY;
		m.row = Find(species, m.d[0x1D] >> 3);
		if (!m.row || m.d[0x1C] > 24) return STRANGE;
		const int l = Level(m), hp = G16(m.v + 8);
		if (l != LevelOf(m.row->growth, Exp(m)) || hp > G16(m.v + 10)) return STRANGE;
		for (int i = 0; i < 6; i++)                                  // the efforts may have grown since the values were calculated
		{
			const int v = G16(m.v + 10 + 2 * i);
			if (v < Value(m, i, l, G32(m.d + 0x74) >> (5 * i) & 31, 0) || v > Value(m, i, l, 31, 252)) return STRANGE;
		}
		return GOOD;
	}
	static void Write(uint8_t *slot, const Mon &m)
	{
		Mon o = m;
		P16(o.d + 6, Sum(o.d));
		const uint32_t seed = Key(o);
		Order(o.d, true); Crypt(o.d + 8, 224, seed); Crypt(o.v, LIVELEN, seed);
		memcpy(slot, o.d, STORED); memcpy(slot + LIVE, o.v, LIVELEN);
	}
	static inline bool Egg(const Mon &m) { return G32(m.d + 0x74) >> 30 & 1; }

	// The experience it should have. A Pokemon that evolves by level-up stops one point before the next level: the
	// game only lets it evolve when it reaches a level in a battle.
	static uint32_t Target(const Mon &m, uint32_t gain, uint32_t factor, bool *waits)
	{
		const uint32_t *e = DEXEXP[m.row->growth], now = Exp(m);
		uint64_t t = (uint64_t)now + (uint64_t)gain * (factor - 1);
		if (t > e[100]) t = e[100];
		int l = LevelOf(m.row->growth, (uint32_t)t);
		*waits = false;
		if (m.row->hold && l >= m.row->hold && l > Level(m))
		{
			if (l > 99) l = 99;
			if (l > Level(m) || now < e[l + 1] - 1) { t = e[l + 1] - 1; *waits = true; }
		}
		return t < now ? now : (uint32_t)t;
	}
	static void Raise(Mon &m, uint32_t exp)
	{
		const int l = LevelOf(m.row->growth, exp), old = G16(m.v + 10);
		P32(m.d + 0x10, exp);
		if (l == Level(m)) return;
		m.v[4] = l;
		for (int i = 0; i < 6; i++) P16(m.v + 10 + 2 * i, Value(m, i, l));
		const int hp = G16(m.v + 8), more = G16(m.v + 10) - old;
		if (hp && more > 0) P16(m.v + 8, hp + more);
	}
	static bool Knows(const Mon &m, int move) { for (int i = 0; i < 4; i++) if (Move(m, i) == move) return true; return false; }
	// The moves of the levels after `from`, up to its level now. Every move once, none that it knows.
	static int NewMoves(const Mon &m, int from, uint16_t *move, uint8_t *level, int max)
	{
		int n = 0;
		for (int i = 0; i < m.row->moves; i++)
		{
			const DexMove &x = DEXMOVE[m.row->first + i];
			bool twice = false;
			for (int k = 0; k < n; k++) twice |= move[k] == x.move;
			if (x.level <= from || x.level > Level(m) || twice || Knows(m, x.move) || n == max) continue;
			move[n] = x.move; level[n++] = x.level;
		}
		return n;
	}
	static int Free(const Mon &m) { for (int i = 0; i < 4; i++) if (!Move(m, i)) return i; return -1; }
	static void Teach(Mon &m, int place, int move)
	{
		P16(m.d + 0x5A + 2 * place, move);
		m.d[0x62 + place] = MOVEPP[move];
		m.d[0x66 + place] = 0;
	}

	// ------------------------------------------------------------ when
	struct Done { uint32_t key, exp; int from, to; bool waits; };
	struct Watch
	{
		uint32_t key[6], exp[6];
		Done done[6];
		int count, calm, tries, junk[6];             // junk: how long a place has been unreadable
		bool fought, seen;                           // seen: a whole party was readable, so the memory is what we think it is
		void Reset() { memset(this, 0, sizeof *this); }

		// Twice a second. true: the experience has been given and has stayed, `done` says to whom.
		bool Tick(uint8_t *party, bool battle, uint32_t factor)
		{
			if (battle) { fought = true; calm = 0; count = 0; return false; }
			Mon m[6]; State s[6];
			int good = 0;
			for (int i = 0; i < 6; i++)
			{
				s[i] = Read(party + i * STEP, m[i]);
				if (s[i] == BUSY && ++junk[i] <= 20) { calm = 0; return false; }     // ten seconds: nothing the game is working on, only junk
				if (s[i] != BUSY) junk[i] = 0;
				good += s[i] == GOOD;
			}
			if (!good) return false;
			if (count)                               // given: does it stay? The game may have been writing the party itself
			{
				if (++calm < 4) return false;
				calm = 0;
				bool lost = false;
				for (int c = 0; c < count; c++)
					for (int i = 0; i < 6; i++)
						if (s[i] == GOOD && Key(m[i]) == done[c].key && Exp(m[i]) < done[c].exp) { lost = true; Raise(m[i], done[c].exp); Write(party + i * STEP, m[i]); }
				if (lost && ++tries < 4) return false;
				Remember(m, s);
				return true;
			}
			if (fought && seen)
			{
				if (++calm < 6) return false;        // three seconds after the battle
				calm = 0; tries = 0; fought = false;
				for (int i = 0; i < 6; i++)
				{
					if (s[i] != GOOD || Egg(m[i]) || factor < 2) continue;
					for (int k = 0; k < 6; k++)
						if (key[k] == Key(m[i]) && Exp(m[i]) > exp[k])
						{
							bool waits;
							const uint32_t t = Target(m[i], Exp(m[i]) - exp[k], factor, &waits);
							const int from = Level(m[i]);
							if (t <= Exp(m[i])) break;
							Raise(m[i], t);
							Write(party + i * STEP, m[i]);
							done[count++] = Done{ Key(m[i]), t, from, Level(m[i]), waits };
							break;
						}
				}
			}
			if (!count) Remember(m, s);
			fought = false; seen = true;
			return false;
		}
		void Remember(const Mon *m, const State *s) { for (int i = 0; i < 6; i++) { key[i] = s[i] == GOOD ? Key(m[i]) : 0; exp[i] = s[i] == GOOD ? Exp(m[i]) : 0; } }
	};
}
