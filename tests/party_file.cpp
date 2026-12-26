// party_file make <before> <after> : a party before and after a battle   |   party_file show <file>
#include "../plugin/levels.h"
#include <stdio.h>
#include <string>
using namespace Levels;
static uint8_t P[6 * STEP];
static void put(int slot, int species, int level, uint32_t key, const char *name, uint32_t more, int m0, int m1, int m2, int m3)
{
	Mon m; memset(&m, 0, sizeof m); P32(m.d, key); P16(m.d + 8, species); m.d[0x1C] = 3; P32(m.d + 0x74, 0x2FFFFFFF & 0x3FFFFFFF);
	for (int i = 0; name[i]; i++) P16(m.d + 0x40 + 2 * i, (uint8_t)name[i]);
	const int mv[4] = { m0, m1, m2, m3 }; for (int i = 0; i < 4; i++) { P16(m.d + 0x5A + 2 * i, mv[i]); m.d[0x62 + i] = MOVEPP[mv[i]]; }
	m.row = Find(species, 0); P32(m.d + 0x10, DEXEXP[m.row->growth][level]); m.v[4] = level; for (int i = 0; i < 6; i++) P16(m.v + 10 + 2 * i, Value(m, i, level)); P16(m.v + 8, G16(m.v + 10) - 3);
	Raise(m, Exp(m) + more); Write(P + slot * STEP, m);
}
static void all(uint32_t a, uint32_t b) { memset(P, 0, sizeof P); put(0, 778, 5, 0x11112000, "Mimi", a, 10, 45, 0, 0); put(1, 129, 5, 0x22224000, "Karpador", b, 150, 0, 0, 0); put(2, 445, 60, 0x9ABC6000, "Garchomp", a, 10, 28, 33, 44); }
int main(int, char **v)
{
	if (std::string(v[1]) == "make") { all(0, 0); FILE *f = fopen(v[2], "wb"); fwrite(P, 1, sizeof P, f); fclose(f); all(30, 20); f = fopen(v[3], "wb"); fwrite(P, 1, sizeof P, f); fclose(f); return 0; }
	FILE *f = fopen(v[2], "rb"); if (!f || fread(P, 1, sizeof P, f) != sizeof P) return 1; fclose(f);
	for (int i = 0; i < 6; i++) { Mon m; State s = Read(P + i * STEP, m); printf("%d: state %d", i, s); if (s == GOOD) { printf(", species %d, level %d, EXP %u, HP %d/%d, moves", m.row->species, Level(m), Exp(m), G16(m.v + 8), G16(m.v + 10)); for (int k = 0; k < 4; k++) printf(" %s,", Move(m, k) ? MOVENAME[0][Move(m, k)] : "-"); } puts(""); }
}
