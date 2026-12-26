#!/usr/bin/env python3
"""The mods of KvC Moon Mods, for Ultra Moon 1.2. Writes mods.h, which the plugin and Moonfix share.
   With a path to JourneyOver's 00040000001B5100.txt it also checks every word against the published codes."""
import os, re, sys
START, R, L = 0x8, 0x100, 0x200
MODS = []
def P(at, now, key=0):               return ('P', at, now, None, key, 0, 0)     # the game's program
def B(at, now, was, set=0):          return ('B', at, now, was, 0, set, 1)      # battle module, loaded for each battle
def F(at, now, was):                 return ('F', at, now, was, 0, 0, 0)        # other modules
def mod(id, name, help, *parts, on=0, ar=None, special=0, guard=(0, 0)):
    MODS.append(dict(id=id, name=name, help=help, parts=parts, on=on, ar=ar, special=special, guard=guard))
def H(s): return [int(x, 16) for x in s.split()]
G = lambda t: MODS.append(dict(group=t))

G('Pokemon and catching')
mod('shiny', 'Always shiny', 'Pokemon you meet or receive are shiny.', P(0x320CF0, H('EA00001C')), on=1)
mod('hatch', 'Eggs hatch at once', 'Eggs in your party hatch without the long walk.',
    P(0x5BBE40, H('E59D000C E59F500C E1500005 03A00000 11A00004 E12FFF1E 00704650')), P(0x4AF604, H('EB04320D')), on=1, ar='Egg Instant Hatch v1.2')
mod('catch', '100% catch rate', 'Every ball catches.',
    P(0x5BBEA0, H('E5D00008 E92D4003 E59D0010 E59F100C E1510000 024000F8 058D0010 E8BD8003 0070C62C')), P(0x4ACD2C, H('EB043C5B')), ar='100%Catch v1.2')
mod('steal', "Catch trainers' Pokemon", "You can throw balls at other trainers' Pokemon.",
    P(0x5BBE60, H('E1A04000 E92D4003 E59D0028 E59F1014 E1510000 05970004 0590000C 03A01000 05C01000 E8BD8003 0070BC2C')), P(0x45D80C, H('EB057993')), ar="Catch Trainer's Pokemon v1.2")
mod('trial', 'Catch during trials', 'Balls also work in trials.',
    B(0x8077D10, H('E3A00001'), H('E3A00000')), B(0x80BC8AC, H('E3A01000'), H('E1A01004')),
    B(0x8077CD8, H('E3A00001'), H('E3A00000'), 1), B(0x80BC874, H('E3A01000'), H('E1A01004'), 1), ar='Can throw Pokeball at Trial v1.2')
mod('daycare', 'Egg from the nursery', 'Hold START while you talk to the nursery lady: she has an egg.',
    P(0x45C62C, H('E3A01001 E5C011E0 EA007D3A'), START), ar='(Hold START)Receive Egg from Daycare v1.2')
mod('ivs', 'Show IVs and EVs', "On a Pokemon's status page: hold L for IVs, START for EVs.",
    *[P(a, H(w), k) for k, ws in ((L, 'EAFFFCE1 EAFFFC06 EAFFFCF9 EAFFFCF3 EAFFFCF8 EAFFFCF2 EAFFFCFF'), (START, 'EAFFFC82 EAFFFBA7 EAFFFCD6 EAFFFCCE EAFFFCC6 EAFFFCBE EAFFFCDE'))
      for a, w in zip((0x4AF638, 0x4AF9A4, 0x4AF768, 0x4AF7B4, 0x4AF9F0, 0x4AFA3C, 0x4AF71C), ws.split())],
    guard=(0x800A21C, 0xEBFFFC13), ar='Hold SELECT to view IVs & START to view EVs on Status Screen v1.2')
mod('tms', 'Any Pokemon learns any TM', 'Also move tutors.', P(0x4ACBEC, H('E3A00001')), ar='Pokemon Can Learn Any HM/TM v1.2')
mod('reminder', 'Move reminder knows all moves', 'Also moves of higher levels.', P(0x4C4EF4, H('E2850001')), P(0x4432CC, H('E3A01C02 E28110D8 E5851004')), ar='Can learn the all moves in Move Reminder v1.2')
mod('rename', 'Rename traded Pokemon', "The name rater accepts other trainers' Pokemon.", P(0x4C6F64, H('E3A00001')), ar='Able to rename Outsider Pokemon in Name Rater v1.2')

G('Battle')
mod('crit', 'Always critical hits', 'All your attacks are critical hits.',
    P(0x5BBB90, H('E59D0000 E92D401E E59A1008 E2813004 E281401C E4932004 E1500002 03A01001 058D1018 E1530004 1AFFFFF9 E8BD801E')),
    B(0x8087FF0, H('EBF976E6'), H('E59D0000')), on=1, ar='Always critical hit v1.2')
mod('onehit', 'One-hit knockout', 'Your attacks knock out at once.',
    P(0x5BBAC0, H('E5960004 E92D401C E59F302C E2834018 E4932004 E1580002 059D1024 03A05000 01C151B0 02411A07 01C152B8 03A05801 E1530004 1AFFFFF5 E8BD801C 300073EC')),
    B(0x8021928, H('EBFB1064'), H('E5960004')), ar='1Hit Kill v1.2')
mod('hp', 'Your HP never drops', 'Your Pokemon take no damage.',
    P(0x5BBBD4, H('E1D021B0 E92D407C E59F2024 E59F3024 E2834018 E4925004 E4936004 E1500005 11500006 03A01000 E1530004 1AFFFFF8 E8BD807C 30000404 300073EC')),
    B(0x8099DC4, H('EBF92F82'), H('E1D021B0')), ar='HP Not Decrease v1.2')
mod('pp', 'Your PP never drops', 'Moves can be used without end.',
    P(0x5BBC14, H('E1A04000 E92D4007 E59F0018 E2801018 E4902004 E1560002 03A04000 E1510000 1AFFFFFA E8BD8007 300073EC')),
    B(0x808FA28, H('EBF95879'), H('E1A04000')), ar='PP Not Decrease v1.2')
for n in (3, 10, 100):
    mod('exp%d' % n, 'EXP x%d' % n, 'Battles give %d times the experience.' % n, P(0x5BBD40, [0xE1D002B2, 0xE92D4002, 0xE3A01000 + n, 0xE0000190, 0xE8BD8002]), P(0x4ACD38, H('EB043C00')))
# ldrh r0,[r0,#0x22]; push {r1,lr}; mov r1,#1000; mul r0,r0,r1; usat r0,#16,r0; pop {r1,pc}
# The cap keeps the value in the range that x100 reaches: the game goes on calculating with it. usat leaves the flags alone.
mod('exp1000', 'EXP x1000', "Up to 1000 times. Capped, so that the game's numbers do not overflow: strong opponents give about as much as with x100.",
    P(0x5BBD40, H('E1D002B2 E92D4002 E3A01FFA E0000190 E6F00010 E8BD8002')), P(0x4ACD38, H('EB043C00')))
mod('quick', 'Fast level-ups', 'With an EXP mod: battles show normal EXP. Three seconds later your Pokemon get the rest, all levels at once, and you choose their new moves: the top screen shows what each one does.', on=1, special=5)
mod('megaflag', 'Mega Evolution unlocked', 'As after the story. Stays in your save.', special=3)
mod('megas', 'Several Mega Evolutions', 'More than one per battle.', B(0x80A6150, H('E3A00000'), H('E12FFF32')), ar='Can use mega evolution multiple times in a fight v1.2')
mod('megakeep', 'Mega Evolution stays', 'Is not undone after the battle.',
    P(0x5BBC54, H('E59D6020 E28F901C E499A004 E35A0000 01A06000 012FFF1E E15A0006 08BD4FF0 012FFF1E EAFFFFF7 0075D0D8 0075D48C 0075D4A4 0075D4C8 0075D4E8 0075D520 0075D548 00324F90 00000000')),
    P(0x324450, H('EB0A5DFF')), ar='Mega evolution does not cancel after battle v1.2')
mod('zmany', 'Several Z-Moves', 'More than one per battle.', B(0x8031E74, H('E3A00000 E5C30005 E1500000'), H('EB0195FE E3500000 E320F000')), ar='Can use Z-moves multiple times v1.1 & v1.2')
mod('zfree', 'Z-Moves without a crystal', 'In battle, hold L while you choose what to do.',
    P(0x5BBDE0, H('E92D407D E1A00006 EA000000 E92D407D E1D510B4 E59D201C E202530F E3550203 18BD807D E59F300C EB000004 E59F3008 EB000002 E8BD807D 30000404 300073EC E2834018 E4935004 E1550002 01A01000 E1530004 1AFFFFFA E12FFF1E')),
    P(0x31C494, H('EB0A7E51')), P(0x31C504, H('EB0A7E38')), P(0x376EB0, H('E3A00000')), P(0x376EB0, H('E3A00001'), L), ar='Z-moves use is possible without Z-Crystal v1.1 & v1.2')
mod('royal', 'Battle Royal: same species', 'Same species allowed in the Battle Royal Dome and Tree.', P(0x1602A4, H('EA000012')), ar='Same pokemon species at Battle Royal Dome & Battle Tree(Super) v1.2')
mod('noforced', 'No forced trainer battles', 'Trainers do not stop you.', F(0x8032034, H('E3A00001'), H('EB00F53B')))
mod('rematch', 'Rematch trainers', 'Hold L and talk to a trainer to battle again.', P(0x4BB03C, H('E3A00000 E12FFF1E'), L), ar='Rematch Trainers (Hold L & talk to Trainers) v1.2')

G('Money and items')
mod('money', 'Money always full', 'Kept at 9,999,999. Stays in your save.', on=1, special=1)
mod('bp', 'Battle Points always full', 'Kept at 9999. Stays in your save.', special=2)
mod('treasure', 'Fast treasure hunt', 'Poke Pelago finds treasure at once.', P(0x44E538, H('E3A04000 E5C34000 E3A04001 E5CC4000')), ar='Fast Treasure Hunt v1.2')
mod('berries', 'Fast berries', 'Poke Pelago berries grow at once.', P(0x44D94C, H('E3A04000 E5C14000 E3A04001 E5CC4000')), ar='Fast Berry Grow v1.2')
mod('beans', 'Always rainbow beans', 'In Poke Pelago.', P(0x44DEC0, H('E3A0600E')), ar='Always Rainbow Pelago Beans v1.2')

G('World and comfort')
mod('text', 'Instant messages', 'Texts appear at once.', P(0x3D1B5C, H('E3A05003')), P(0x3D12B8, H('E3A04003')), ar='Instant Messages v1.2')
mod('skip', 'Hold A to skip texts', 'After half a second, texts and level-up windows run through (it taps B for you). Let go when a Pokemon evolves: B stops that.', special=4)
mod('walk', 'Walk faster', '1.4 times the speed.', P(0x3AAEB4, H('3FB33333')))
mod('walls', 'Walk through walls', 'While you hold R. Do not save inside a wall.', P(0x3AD22C, H('E1A00000'), R), P(0x3AD360, H('E1A00000'), R), ar='(Hold R)Walk through Walls v1.2')
mod('outlines', 'No outlines', 'Removes the black lines around people. Lighter for the 3DS.', P(0x42FBA8, H('E320F000')), ar='No Outlines v1.2')
mod('camera', 'Camera further away', 'You see more of the map.', P(0x5BBF80, H('ED940A1C ED9F1A03 EE300A01 ED840A1C E2840004 E12FFF1E C4BB8000')),
    F(0x803B920, H('EBFAA996'), H('E2840004')), ar='Camera zoom out(SELECT+L)Enable, (SELECT+R)Disable v1.1 & v1.2')
mod('pc', 'PC box anywhere', 'Hold START and open OPTIONS in the menu.',
    P(0x5BBEE0, H('E92D400E E59F1074 E5912000 E3A03000 E5813000 E3A03C13 E2833093 E1520003 03A04000 11A04000 E8BD800E E350000E EAF70DE3 E92D400F E24DD010 E3A00000 E58D0000 E58D0004 E58D0008 E58D000C E1A03000 E1A02000 E3A01C13 E2811093 E59F0018 E5801000 E59F0014 E5900000 EBF77D15 E3A00002 E28DD010 E8BD800F 00669000 006A59C4')),
    P(0x37DB28, H('EB08F8F7')), P(0x38B030, H('EB08C3AA')), P(0x5BBF10, H('1AF70DE3'), START), ar='(Hold START and Open OPTIONS menu)Access the PC from anywhere v1.2')
mod('wormhole', 'Ultra Beast wormholes', 'Every wormhole leads to an Ultra Beast.', P(0x2DD36C, H('E3A01000')), ar='Always UB Wormhole v1.2')
mod('scan', 'Endless Island Scans', 'As often as you like.', P(0x455678, H('E2400000')), ar='Infinite Island Scans v1.2')
mod('qr100', 'QR scan gives 100 points', 'One scan is enough for an Island Scan.', P(0x4555A0, H('E3510000')), ar='QR Scan is 100 Points v1.2')
mod('qrwait', 'No waiting for QR scans', 'Scan again straight away.', P(0x4553D8, H('E3A00000')), ar='No QR Scanning Wait Time v1.2')

NOTES = [  # soft: both work, but one spoils the other
    ('shiny', 'onehit', 'One-hit knockout can finish a shiny before you catch it.'),
    ('catch', 'onehit', 'One-hit knockout leaves nothing to catch: throw the ball first.'),
    ('steal', 'onehit', "One-hit knockout leaves nothing to catch: throw the ball first."),
    ('crit', 'onehit', 'Critical hits make no difference with one-hit knockouts.'),
    ('skip', 'exp1000', 'After a big level-up, let go of A before the evolution, or it is stopped.'),
    ('skip', 'exp100', 'After a big level-up, let go of A before the evolution, or it is stopped.'),
    ('noforced', 'rematch', 'Without trainer battles, rematches may not start.'),
]
mods = [m for m in MODS if 'id' in m]
ix = {m['id']: i for i, m in enumerate(mods)}
def span(m): return [(p[1], p[1] + 4 * len(p[2])) for p in m['parts']]
clash = []
KEY = {START: 'START', R: 'R', L: 'L'}
for i, a in enumerate(mods):
    for b in mods[i + 1:]:
        if any(x < v and u < y for x, y in span(a) for u, v in span(b)):
            clash.append((ix[a['id']], ix[b['id']], 1, 'Both change the same place in the game: only one can work.'))
        else:
            note = next((t for x, y, t in NOTES if {x, y} == {a['id'], b['id']}), None)
            k = {p[4] for p in a['parts'] if p[4]} & {p[4] for p in b['parts'] if p[4]}
            if note: clash.append((ix[a['id']], ix[b['id']], 0, note))
            elif k: clash.append((ix[a['id']], ix[b['id']], 0, 'Both react to %s: they can get in each other\'s way.' % ' and '.join(sorted(KEY[x] for x in k))))
for m in mods:   # every jump into the added code must hit the start of a piece of it
    starts = {p[1] for p in m['parts'] if p[0] == 'P'}
    for p in m['parts']:
        for i, w in enumerate(p[2]):
            if w >> 24 == 0xEB and p[1] < 0x5BB000 or (w >> 24 == 0xEB and p[1] >= 0x8000000):
                o = w & 0xFFFFFF; o -= (o & 0x800000) << 1; t = p[1] + 4 * i + 8 + 4 * o
                if p[1] >= 0x8000000: t -= 0x792A000   # modules run 0x792A000 below where they lie in memory
                body = [q for q in m['parts'] if q[0] == 'P' and q[1] <= t < q[1] + 4 * len(q[2])]
                assert body, (m['id'], hex(p[1]), hex(t))

def check(path):
    txt = open(path, encoding='utf-8', errors='replace').read().replace('\r', '')
    codes = {}
    for b in re.split(r'\n(?=\[)', txt):
        n = re.match(r'\[(.*)\]', b)
        if n and n.group(1) not in codes: codes[n.group(1)] = [tuple(int(x, 16) for x in l.split()) for l in b.split('\n')[1:] if re.fullmatch(r'[0-9A-Fa-f]{8} [0-9A-Fa-f]{8}\s*', l)]
    ok = 0
    for m in mods:
        if not m['ar']: print('  not in the published list, taken from the other plugins or a save value:', m['id']); continue
        want, L_, i, orig = {}, codes[m['ar']], 0, {}
        while i < len(L_):
            a, v = L_[i]; i += 1; t = a >> 28
            if t == 0 and not 0x669000 <= a < 0x66A000: want.setdefault(a, []).append(v)
            elif t == 5: orig[a & 0xFFFFFFF] = v
            elif t == 14:
                w = []
                while len(w) * 4 < v: w += L_[i]; i += 1
                for n, x in enumerate(w[:v // 4]): want.setdefault(a & 0xFFFFFFF, []).append(x); a += 4
        mine = {}
        for p in m['parts']:
            if p[5]: continue
            for n, x in enumerate(p[2]): mine.setdefault(p[1] + 4 * n, []).append(x)
            if p[3]:
                for n, x in enumerate(p[3]):
                    if p[1] + 4 * n in orig: assert orig[p[1] + 4 * n] == x, (m['id'], hex(p[1]))
        assert set(mine) == set(want), (m['id'], [hex(x) for x in set(mine) ^ set(want)])
        for a in mine:
            for x in mine[a]: assert x in want[a], (m['id'], hex(a), hex(x), [hex(y) for y in want[a]])
        ok += 1
    print('%d of %d mods equal the published codes word for word' % (ok, len(mods)))

if __name__ == '__main__':
    if len(sys.argv) > 1: check(sys.argv[1])
    o = ['// Made by mods.py. Do not edit.', '#pragma once', '#include <stdint.h>',
         "typedef struct { uint32_t at; const uint32_t *now, *was; uint16_t key; uint8_t n; char kind; uint8_t set, battle; } ModPart;",
         'typedef struct { const char *id, *name, *help; const ModPart *part; uint8_t parts, on, special; uint32_t guard, guard_is; } ModInfo;',
         'typedef struct { uint8_t a, b, hard; const char *why; } ModClash;', 'typedef struct { uint8_t first; const char *name; } ModGroup;']
    for i, m in enumerate(mods):
        ps = []
        for j, p in enumerate(m['parts']):
            for nm, w in (('n', p[2]), ('w', p[3])):
                if w: o.append('static const uint32_t m%d%s%d[] = { %s };' % (i, nm, j, ', '.join('0x%08X' % x for x in w)))
            ps.append("{ 0x%X, m%dn%d, %s, 0x%X, %d, '%s', %d, %d }" % (p[1], i, j, 'm%dw%d' % (i, j) if p[3] else '0', p[4], len(p[2]), p[0], p[5], p[6]))
        if ps: o.append('static const ModPart m%dp[] = { %s };' % (i, ', '.join(ps)))
    q = lambda s: '"%s"' % s.replace('"', '\\"')
    o.append('#define MODS %d\nstatic const ModInfo MOD[MODS] = {' % len(mods))
    for i, m in enumerate(mods):
        o.append('\t{ %s, %s, %s, %s, %d, %d, %d, 0x%X, 0x%X },' % (q(m['id']), q(m['name']), q(m['help']), 'm%dp' % i if m['parts'] else '0', len(m['parts']), m['on'], m['special'], *m['guard']))
    o.append('};\n#define CLASHES %d\nstatic const ModClash CLASH[CLASHES] = {' % len(clash))
    o += ['\t{ %d, %d, %d, %s },' % (a, b, h, q(t)) for a, b, h, t in clash]
    n = 0; gs = []
    for m in MODS:
        if 'group' in m: gs.append('{ %d, %s }' % (n, q(m['group'])))
        else: n += 1
    o.append('};\n#define GROUPS %d\nstatic const ModGroup GROUP[GROUPS] = { %s };' % (len(gs), ', '.join(gs)))
    open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'mods.h'), 'w').write('\n'.join(o) + '\n')
    for a, b, h, t in clash: print('  clash' if h else '  note ', mods[a]['id'], '+', mods[b]['id'], '-', t)
