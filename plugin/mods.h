// Made by mods.py. Do not edit.
#pragma once
#include <stdint.h>
typedef struct { uint32_t at; const uint32_t *now, *was; uint16_t key; uint8_t n; char kind; uint8_t set, battle; } ModPart;
typedef struct { const char *id, *name, *help; const ModPart *part; uint8_t parts, on, special; uint32_t guard, guard_is; } ModInfo;
typedef struct { uint8_t a, b, hard; const char *why; } ModClash;
typedef struct { uint8_t first; const char *name; } ModGroup;
static const uint32_t m0n0[] = { 0xEA00001C };
static const ModPart m0p[] = { { 0x320CF0, m0n0, 0, 0x0, 1, 'P', 0, 0 } };
static const uint32_t m1n0[] = { 0xE59D000C, 0xE59F500C, 0xE1500005, 0x03A00000, 0x11A00004, 0xE12FFF1E, 0x00704650 };
static const uint32_t m1n1[] = { 0xEB04320D };
static const ModPart m1p[] = { { 0x5BBE40, m1n0, 0, 0x0, 7, 'P', 0, 0 }, { 0x4AF604, m1n1, 0, 0x0, 1, 'P', 0, 0 } };
static const uint32_t m2n0[] = { 0xE5D00008, 0xE92D4003, 0xE59D0010, 0xE59F100C, 0xE1510000, 0x024000F8, 0x058D0010, 0xE8BD8003, 0x0070C62C };
static const uint32_t m2n1[] = { 0xEB043C5B };
static const ModPart m2p[] = { { 0x5BBEA0, m2n0, 0, 0x0, 9, 'P', 0, 0 }, { 0x4ACD2C, m2n1, 0, 0x0, 1, 'P', 0, 0 } };
static const uint32_t m3n0[] = { 0xE1A04000, 0xE92D4003, 0xE59D0028, 0xE59F1014, 0xE1510000, 0x05970004, 0x0590000C, 0x03A01000, 0x05C01000, 0xE8BD8003, 0x0070BC2C };
static const uint32_t m3n1[] = { 0xEB057993 };
static const ModPart m3p[] = { { 0x5BBE60, m3n0, 0, 0x0, 11, 'P', 0, 0 }, { 0x45D80C, m3n1, 0, 0x0, 1, 'P', 0, 0 } };
static const uint32_t m4n0[] = { 0xE3A00001 };
static const uint32_t m4w0[] = { 0xE3A00000 };
static const uint32_t m4n1[] = { 0xE3A01000 };
static const uint32_t m4w1[] = { 0xE1A01004 };
static const uint32_t m4n2[] = { 0xE3A00001 };
static const uint32_t m4w2[] = { 0xE3A00000 };
static const uint32_t m4n3[] = { 0xE3A01000 };
static const uint32_t m4w3[] = { 0xE1A01004 };
static const ModPart m4p[] = { { 0x8077D10, m4n0, m4w0, 0x0, 1, 'B', 0, 1 }, { 0x80BC8AC, m4n1, m4w1, 0x0, 1, 'B', 0, 1 }, { 0x8077CD8, m4n2, m4w2, 0x0, 1, 'B', 1, 1 }, { 0x80BC874, m4n3, m4w3, 0x0, 1, 'B', 1, 1 } };
static const uint32_t m5n0[] = { 0xE3A01001, 0xE5C011E0, 0xEA007D3A };
static const ModPart m5p[] = { { 0x45C62C, m5n0, 0, 0x8, 3, 'P', 0, 0 } };
static const uint32_t m6n0[] = { 0xEAFFFCE1 };
static const uint32_t m6n1[] = { 0xEAFFFC06 };
static const uint32_t m6n2[] = { 0xEAFFFCF9 };
static const uint32_t m6n3[] = { 0xEAFFFCF3 };
static const uint32_t m6n4[] = { 0xEAFFFCF8 };
static const uint32_t m6n5[] = { 0xEAFFFCF2 };
static const uint32_t m6n6[] = { 0xEAFFFCFF };
static const uint32_t m6n7[] = { 0xEAFFFC82 };
static const uint32_t m6n8[] = { 0xEAFFFBA7 };
static const uint32_t m6n9[] = { 0xEAFFFCD6 };
static const uint32_t m6n10[] = { 0xEAFFFCCE };
static const uint32_t m6n11[] = { 0xEAFFFCC6 };
static const uint32_t m6n12[] = { 0xEAFFFCBE };
static const uint32_t m6n13[] = { 0xEAFFFCDE };
static const ModPart m6p[] = { { 0x4AF638, m6n0, 0, 0x200, 1, 'P', 0, 0 }, { 0x4AF9A4, m6n1, 0, 0x200, 1, 'P', 0, 0 }, { 0x4AF768, m6n2, 0, 0x200, 1, 'P', 0, 0 }, { 0x4AF7B4, m6n3, 0, 0x200, 1, 'P', 0, 0 }, { 0x4AF9F0, m6n4, 0, 0x200, 1, 'P', 0, 0 }, { 0x4AFA3C, m6n5, 0, 0x200, 1, 'P', 0, 0 }, { 0x4AF71C, m6n6, 0, 0x200, 1, 'P', 0, 0 }, { 0x4AF638, m6n7, 0, 0x8, 1, 'P', 0, 0 }, { 0x4AF9A4, m6n8, 0, 0x8, 1, 'P', 0, 0 }, { 0x4AF768, m6n9, 0, 0x8, 1, 'P', 0, 0 }, { 0x4AF7B4, m6n10, 0, 0x8, 1, 'P', 0, 0 }, { 0x4AF9F0, m6n11, 0, 0x8, 1, 'P', 0, 0 }, { 0x4AFA3C, m6n12, 0, 0x8, 1, 'P', 0, 0 }, { 0x4AF71C, m6n13, 0, 0x8, 1, 'P', 0, 0 } };
static const uint32_t m7n0[] = { 0xE3A00001 };
static const ModPart m7p[] = { { 0x4ACBEC, m7n0, 0, 0x0, 1, 'P', 0, 0 } };
static const uint32_t m8n0[] = { 0xE2850001 };
static const uint32_t m8n1[] = { 0xE3A01C02, 0xE28110D8, 0xE5851004 };
static const ModPart m8p[] = { { 0x4C4EF4, m8n0, 0, 0x0, 1, 'P', 0, 0 }, { 0x4432CC, m8n1, 0, 0x0, 3, 'P', 0, 0 } };
static const uint32_t m9n0[] = { 0xE3A00001 };
static const ModPart m9p[] = { { 0x4C6F64, m9n0, 0, 0x0, 1, 'P', 0, 0 } };
static const uint32_t m10n0[] = { 0xE59D0000, 0xE92D401E, 0xE59A1008, 0xE2813004, 0xE281401C, 0xE4932004, 0xE1500002, 0x03A01001, 0x058D1018, 0xE1530004, 0x1AFFFFF9, 0xE8BD801E };
static const uint32_t m10n1[] = { 0xEBF976E6 };
static const uint32_t m10w1[] = { 0xE59D0000 };
static const ModPart m10p[] = { { 0x5BBB90, m10n0, 0, 0x0, 12, 'P', 0, 0 }, { 0x8087FF0, m10n1, m10w1, 0x0, 1, 'B', 0, 1 } };
static const uint32_t m11n0[] = { 0xE5960004, 0xE92D401C, 0xE59F302C, 0xE2834018, 0xE4932004, 0xE1580002, 0x059D1024, 0x03A05000, 0x01C151B0, 0x02411A07, 0x01C152B8, 0x03A05801, 0xE1530004, 0x1AFFFFF5, 0xE8BD801C, 0x300073EC };
static const uint32_t m11n1[] = { 0xEBFB1064 };
static const uint32_t m11w1[] = { 0xE5960004 };
static const ModPart m11p[] = { { 0x5BBAC0, m11n0, 0, 0x0, 16, 'P', 0, 0 }, { 0x8021928, m11n1, m11w1, 0x0, 1, 'B', 0, 1 } };
static const uint32_t m12n0[] = { 0xE1D021B0, 0xE92D407C, 0xE59F2024, 0xE59F3024, 0xE2834018, 0xE4925004, 0xE4936004, 0xE1500005, 0x11500006, 0x03A01000, 0xE1530004, 0x1AFFFFF8, 0xE8BD807C, 0x30000404, 0x300073EC };
static const uint32_t m12n1[] = { 0xEBF92F82 };
static const uint32_t m12w1[] = { 0xE1D021B0 };
static const ModPart m12p[] = { { 0x5BBBD4, m12n0, 0, 0x0, 15, 'P', 0, 0 }, { 0x8099DC4, m12n1, m12w1, 0x0, 1, 'B', 0, 1 } };
static const uint32_t m13n0[] = { 0xE1A04000, 0xE92D4007, 0xE59F0018, 0xE2801018, 0xE4902004, 0xE1560002, 0x03A04000, 0xE1510000, 0x1AFFFFFA, 0xE8BD8007, 0x300073EC };
static const uint32_t m13n1[] = { 0xEBF95879 };
static const uint32_t m13w1[] = { 0xE1A04000 };
static const ModPart m13p[] = { { 0x5BBC14, m13n0, 0, 0x0, 11, 'P', 0, 0 }, { 0x808FA28, m13n1, m13w1, 0x0, 1, 'B', 0, 1 } };
static const uint32_t m14n0[] = { 0xE1D002B2, 0xE92D4002, 0xE3A01003, 0xE0000190, 0xE8BD8002 };
static const uint32_t m14n1[] = { 0xEB043C00 };
static const ModPart m14p[] = { { 0x5BBD40, m14n0, 0, 0x0, 5, 'P', 0, 0 }, { 0x4ACD38, m14n1, 0, 0x0, 1, 'P', 0, 0 } };
static const uint32_t m15n0[] = { 0xE1D002B2, 0xE92D4002, 0xE3A0100A, 0xE0000190, 0xE8BD8002 };
static const uint32_t m15n1[] = { 0xEB043C00 };
static const ModPart m15p[] = { { 0x5BBD40, m15n0, 0, 0x0, 5, 'P', 0, 0 }, { 0x4ACD38, m15n1, 0, 0x0, 1, 'P', 0, 0 } };
static const uint32_t m16n0[] = { 0xE1D002B2, 0xE92D4002, 0xE3A01064, 0xE0000190, 0xE8BD8002 };
static const uint32_t m16n1[] = { 0xEB043C00 };
static const ModPart m16p[] = { { 0x5BBD40, m16n0, 0, 0x0, 5, 'P', 0, 0 }, { 0x4ACD38, m16n1, 0, 0x0, 1, 'P', 0, 0 } };
static const uint32_t m17n0[] = { 0xE1D002B2, 0xE92D4002, 0xE3A01FFA, 0xE0000190, 0xE6F00010, 0xE8BD8002 };
static const uint32_t m17n1[] = { 0xEB043C00 };
static const ModPart m17p[] = { { 0x5BBD40, m17n0, 0, 0x0, 6, 'P', 0, 0 }, { 0x4ACD38, m17n1, 0, 0x0, 1, 'P', 0, 0 } };
static const uint32_t m20n0[] = { 0xE3A00000 };
static const uint32_t m20w0[] = { 0xE12FFF32 };
static const ModPart m20p[] = { { 0x80A6150, m20n0, m20w0, 0x0, 1, 'B', 0, 1 } };
static const uint32_t m21n0[] = { 0xE59D6020, 0xE28F901C, 0xE499A004, 0xE35A0000, 0x01A06000, 0x012FFF1E, 0xE15A0006, 0x08BD4FF0, 0x012FFF1E, 0xEAFFFFF7, 0x0075D0D8, 0x0075D48C, 0x0075D4A4, 0x0075D4C8, 0x0075D4E8, 0x0075D520, 0x0075D548, 0x00324F90, 0x00000000 };
static const uint32_t m21n1[] = { 0xEB0A5DFF };
static const ModPart m21p[] = { { 0x5BBC54, m21n0, 0, 0x0, 19, 'P', 0, 0 }, { 0x324450, m21n1, 0, 0x0, 1, 'P', 0, 0 } };
static const uint32_t m22n0[] = { 0xE3A00000, 0xE5C30005, 0xE1500000 };
static const uint32_t m22w0[] = { 0xEB0195FE, 0xE3500000, 0xE320F000 };
static const ModPart m22p[] = { { 0x8031E74, m22n0, m22w0, 0x0, 3, 'B', 0, 1 } };
static const uint32_t m23n0[] = { 0xE92D407D, 0xE1A00006, 0xEA000000, 0xE92D407D, 0xE1D510B4, 0xE59D201C, 0xE202530F, 0xE3550203, 0x18BD807D, 0xE59F300C, 0xEB000004, 0xE59F3008, 0xEB000002, 0xE8BD807D, 0x30000404, 0x300073EC, 0xE2834018, 0xE4935004, 0xE1550002, 0x01A01000, 0xE1530004, 0x1AFFFFFA, 0xE12FFF1E };
static const uint32_t m23n1[] = { 0xEB0A7E51 };
static const uint32_t m23n2[] = { 0xEB0A7E38 };
static const uint32_t m23n3[] = { 0xE3A00000 };
static const uint32_t m23n4[] = { 0xE3A00001 };
static const ModPart m23p[] = { { 0x5BBDE0, m23n0, 0, 0x0, 23, 'P', 0, 0 }, { 0x31C494, m23n1, 0, 0x0, 1, 'P', 0, 0 }, { 0x31C504, m23n2, 0, 0x0, 1, 'P', 0, 0 }, { 0x376EB0, m23n3, 0, 0x0, 1, 'P', 0, 0 }, { 0x376EB0, m23n4, 0, 0x200, 1, 'P', 0, 0 } };
static const uint32_t m24n0[] = { 0xEA000012 };
static const ModPart m24p[] = { { 0x1602A4, m24n0, 0, 0x0, 1, 'P', 0, 0 } };
static const uint32_t m25n0[] = { 0xE3A00001 };
static const uint32_t m25w0[] = { 0xEB00F53B };
static const ModPart m25p[] = { { 0x8032034, m25n0, m25w0, 0x0, 1, 'F', 0, 0 } };
static const uint32_t m26n0[] = { 0xE3A00000, 0xE12FFF1E };
static const ModPart m26p[] = { { 0x4BB03C, m26n0, 0, 0x200, 2, 'P', 0, 0 } };
static const uint32_t m29n0[] = { 0xE3A04000, 0xE5C34000, 0xE3A04001, 0xE5CC4000 };
static const ModPart m29p[] = { { 0x44E538, m29n0, 0, 0x0, 4, 'P', 0, 0 } };
static const uint32_t m30n0[] = { 0xE3A04000, 0xE5C14000, 0xE3A04001, 0xE5CC4000 };
static const ModPart m30p[] = { { 0x44D94C, m30n0, 0, 0x0, 4, 'P', 0, 0 } };
static const uint32_t m31n0[] = { 0xE3A0600E };
static const ModPart m31p[] = { { 0x44DEC0, m31n0, 0, 0x0, 1, 'P', 0, 0 } };
static const uint32_t m32n0[] = { 0xE3A05003 };
static const uint32_t m32n1[] = { 0xE3A04003 };
static const ModPart m32p[] = { { 0x3D1B5C, m32n0, 0, 0x0, 1, 'P', 0, 0 }, { 0x3D12B8, m32n1, 0, 0x0, 1, 'P', 0, 0 } };
static const uint32_t m34n0[] = { 0x3FB33333 };
static const ModPart m34p[] = { { 0x3AAEB4, m34n0, 0, 0x0, 1, 'P', 0, 0 } };
static const uint32_t m35n0[] = { 0xE1A00000 };
static const uint32_t m35n1[] = { 0xE1A00000 };
static const ModPart m35p[] = { { 0x3AD22C, m35n0, 0, 0x100, 1, 'P', 0, 0 }, { 0x3AD360, m35n1, 0, 0x100, 1, 'P', 0, 0 } };
static const uint32_t m36n0[] = { 0xE320F000 };
static const ModPart m36p[] = { { 0x42FBA8, m36n0, 0, 0x0, 1, 'P', 0, 0 } };
static const uint32_t m37n0[] = { 0xED940A1C, 0xED9F1A03, 0xEE300A01, 0xED840A1C, 0xE2840004, 0xE12FFF1E, 0xC4BB8000 };
static const uint32_t m37n1[] = { 0xEBFAA996 };
static const uint32_t m37w1[] = { 0xE2840004 };
static const ModPart m37p[] = { { 0x5BBF80, m37n0, 0, 0x0, 7, 'P', 0, 0 }, { 0x803B920, m37n1, m37w1, 0x0, 1, 'F', 0, 0 } };
static const uint32_t m38n0[] = { 0xE92D400E, 0xE59F1074, 0xE5912000, 0xE3A03000, 0xE5813000, 0xE3A03C13, 0xE2833093, 0xE1520003, 0x03A04000, 0x11A04000, 0xE8BD800E, 0xE350000E, 0xEAF70DE3, 0xE92D400F, 0xE24DD010, 0xE3A00000, 0xE58D0000, 0xE58D0004, 0xE58D0008, 0xE58D000C, 0xE1A03000, 0xE1A02000, 0xE3A01C13, 0xE2811093, 0xE59F0018, 0xE5801000, 0xE59F0014, 0xE5900000, 0xEBF77D15, 0xE3A00002, 0xE28DD010, 0xE8BD800F, 0x00669000, 0x006A59C4 };
static const uint32_t m38n1[] = { 0xEB08F8F7 };
static const uint32_t m38n2[] = { 0xEB08C3AA };
static const uint32_t m38n3[] = { 0x1AF70DE3 };
static const ModPart m38p[] = { { 0x5BBEE0, m38n0, 0, 0x0, 34, 'P', 0, 0 }, { 0x37DB28, m38n1, 0, 0x0, 1, 'P', 0, 0 }, { 0x38B030, m38n2, 0, 0x0, 1, 'P', 0, 0 }, { 0x5BBF10, m38n3, 0, 0x8, 1, 'P', 0, 0 } };
static const uint32_t m39n0[] = { 0xE3A01000 };
static const ModPart m39p[] = { { 0x2DD36C, m39n0, 0, 0x0, 1, 'P', 0, 0 } };
static const uint32_t m40n0[] = { 0xE2400000 };
static const ModPart m40p[] = { { 0x455678, m40n0, 0, 0x0, 1, 'P', 0, 0 } };
static const uint32_t m41n0[] = { 0xE3510000 };
static const ModPart m41p[] = { { 0x4555A0, m41n0, 0, 0x0, 1, 'P', 0, 0 } };
static const uint32_t m42n0[] = { 0xE3A00000 };
static const ModPart m42p[] = { { 0x4553D8, m42n0, 0, 0x0, 1, 'P', 0, 0 } };
#define MODS 43
static const ModInfo MOD[MODS] = {
	{ "shiny", "Always shiny", "Pokemon you meet or receive are shiny.", m0p, 1, 1, 0, 0x0, 0x0 },
	{ "hatch", "Eggs hatch at once", "Eggs in your party hatch without the long walk.", m1p, 2, 1, 0, 0x0, 0x0 },
	{ "catch", "100% catch rate", "Every ball catches.", m2p, 2, 0, 0, 0x0, 0x0 },
	{ "steal", "Catch trainers' Pokemon", "You can throw balls at other trainers' Pokemon.", m3p, 2, 0, 0, 0x0, 0x0 },
	{ "trial", "Catch during trials", "Balls also work in trials.", m4p, 4, 0, 0, 0x0, 0x0 },
	{ "daycare", "Egg from the nursery", "Hold START while you talk to the nursery lady: she has an egg.", m5p, 1, 0, 0, 0x0, 0x0 },
	{ "ivs", "Show IVs and EVs", "On a Pokemon's status page: hold L for IVs, START for EVs.", m6p, 14, 0, 0, 0x800A21C, 0xEBFFFC13 },
	{ "tms", "Any Pokemon learns any TM", "Also move tutors.", m7p, 1, 0, 0, 0x0, 0x0 },
	{ "reminder", "Move reminder knows all moves", "Also moves of higher levels.", m8p, 2, 0, 0, 0x0, 0x0 },
	{ "rename", "Rename traded Pokemon", "The name rater accepts other trainers' Pokemon.", m9p, 1, 0, 0, 0x0, 0x0 },
	{ "crit", "Always critical hits", "All your attacks are critical hits.", m10p, 2, 1, 0, 0x0, 0x0 },
	{ "onehit", "One-hit knockout", "Your attacks knock out at once.", m11p, 2, 0, 0, 0x0, 0x0 },
	{ "hp", "Your HP never drops", "Your Pokemon take no damage.", m12p, 2, 0, 0, 0x0, 0x0 },
	{ "pp", "Your PP never drops", "Moves can be used without end.", m13p, 2, 0, 0, 0x0, 0x0 },
	{ "exp3", "EXP x3", "Battles give 3 times the experience.", m14p, 2, 0, 0, 0x0, 0x0 },
	{ "exp10", "EXP x10", "Battles give 10 times the experience.", m15p, 2, 0, 0, 0x0, 0x0 },
	{ "exp100", "EXP x100", "Battles give 100 times the experience.", m16p, 2, 0, 0, 0x0, 0x0 },
	{ "exp1000", "EXP x1000", "Up to 1000 times. Capped, so that the game's numbers do not overflow: strong opponents give about as much as with x100.", m17p, 2, 0, 0, 0x0, 0x0 },
	{ "quick", "Fast level-ups", "With an EXP mod: battles show normal EXP. Three seconds later your Pokemon get the rest, all levels at once, and you choose their new moves: the top screen shows what each one does.", 0, 0, 1, 5, 0x0, 0x0 },
	{ "megaflag", "Mega Evolution unlocked", "As after the story. Stays in your save.", 0, 0, 0, 3, 0x0, 0x0 },
	{ "megas", "Several Mega Evolutions", "More than one per battle.", m20p, 1, 0, 0, 0x0, 0x0 },
	{ "megakeep", "Mega Evolution stays", "Is not undone after the battle.", m21p, 2, 0, 0, 0x0, 0x0 },
	{ "zmany", "Several Z-Moves", "More than one per battle.", m22p, 1, 0, 0, 0x0, 0x0 },
	{ "zfree", "Z-Moves without a crystal", "In battle, hold L while you choose what to do.", m23p, 5, 0, 0, 0x0, 0x0 },
	{ "royal", "Battle Royal: same species", "Same species allowed in the Battle Royal Dome and Tree.", m24p, 1, 0, 0, 0x0, 0x0 },
	{ "noforced", "No forced trainer battles", "Trainers do not stop you.", m25p, 1, 0, 0, 0x0, 0x0 },
	{ "rematch", "Rematch trainers", "Hold L and talk to a trainer to battle again.", m26p, 1, 0, 0, 0x0, 0x0 },
	{ "money", "Money always full", "Kept at 9,999,999. Stays in your save.", 0, 0, 1, 1, 0x0, 0x0 },
	{ "bp", "Battle Points always full", "Kept at 9999. Stays in your save.", 0, 0, 0, 2, 0x0, 0x0 },
	{ "treasure", "Fast treasure hunt", "Poke Pelago finds treasure at once.", m29p, 1, 0, 0, 0x0, 0x0 },
	{ "berries", "Fast berries", "Poke Pelago berries grow at once.", m30p, 1, 0, 0, 0x0, 0x0 },
	{ "beans", "Always rainbow beans", "In Poke Pelago.", m31p, 1, 0, 0, 0x0, 0x0 },
	{ "text", "Instant messages", "Texts appear at once.", m32p, 2, 0, 0, 0x0, 0x0 },
	{ "skip", "Hold A to skip texts", "After half a second, texts and level-up windows run through (it taps B for you). Let go when a Pokemon evolves: B stops that.", 0, 0, 0, 4, 0x0, 0x0 },
	{ "walk", "Walk faster", "1.4 times the speed.", m34p, 1, 0, 0, 0x0, 0x0 },
	{ "walls", "Walk through walls", "While you hold R. Do not save inside a wall.", m35p, 2, 0, 0, 0x0, 0x0 },
	{ "outlines", "No outlines", "Removes the black lines around people. Lighter for the 3DS.", m36p, 1, 0, 0, 0x0, 0x0 },
	{ "camera", "Camera further away", "You see more of the map.", m37p, 2, 0, 0, 0x0, 0x0 },
	{ "pc", "PC box anywhere", "Hold START and open OPTIONS in the menu.", m38p, 4, 0, 0, 0x0, 0x0 },
	{ "wormhole", "Ultra Beast wormholes", "Every wormhole leads to an Ultra Beast.", m39p, 1, 0, 0, 0x0, 0x0 },
	{ "scan", "Endless Island Scans", "As often as you like.", m40p, 1, 0, 0, 0x0, 0x0 },
	{ "qr100", "QR scan gives 100 points", "One scan is enough for an Island Scan.", m41p, 1, 0, 0, 0x0, 0x0 },
	{ "qrwait", "No waiting for QR scans", "Scan again straight away.", m42p, 1, 0, 0, 0x0, 0x0 },
};
#define CLASHES 19
static const ModClash CLASH[CLASHES] = {
	{ 0, 11, 0, "One-hit knockout can finish a shiny before you catch it." },
	{ 2, 11, 0, "One-hit knockout leaves nothing to catch: throw the ball first." },
	{ 3, 11, 0, "One-hit knockout leaves nothing to catch: throw the ball first." },
	{ 5, 6, 0, "Both react to START: they can get in each other's way." },
	{ 5, 38, 0, "Both react to START: they can get in each other's way." },
	{ 6, 23, 0, "Both react to L: they can get in each other's way." },
	{ 6, 26, 0, "Both react to L: they can get in each other's way." },
	{ 6, 38, 0, "Both react to START: they can get in each other's way." },
	{ 10, 11, 0, "Critical hits make no difference with one-hit knockouts." },
	{ 14, 15, 1, "Both change the same place in the game: only one can work." },
	{ 14, 16, 1, "Both change the same place in the game: only one can work." },
	{ 14, 17, 1, "Both change the same place in the game: only one can work." },
	{ 15, 16, 1, "Both change the same place in the game: only one can work." },
	{ 15, 17, 1, "Both change the same place in the game: only one can work." },
	{ 16, 17, 1, "Both change the same place in the game: only one can work." },
	{ 16, 33, 0, "After a big level-up, let go of A before the evolution, or it is stopped." },
	{ 17, 33, 0, "After a big level-up, let go of A before the evolution, or it is stopped." },
	{ 23, 26, 0, "Both react to L: they can get in each other's way." },
	{ 25, 26, 0, "Without trainer battles, rematches may not start." },
};
#define GROUPS 4
static const ModGroup GROUP[GROUPS] = { { 0, "Pokemon and catching" }, { 10, "Battle" }, { 27, "Money and items" }, { 32, "World and comfort" } };
