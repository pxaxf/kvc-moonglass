#!/usr/bin/env python3
"""The HeartGold mods of KvC Moonfix. Writes mods.h.

A mod is a set of changes to the game's own machine code, sent to the game as Action Replay codes by
TWiLight Menu++ / nds-bootstrap. The addresses differ from language to language, so none are stored here:
every change carries a short pattern of the code around it, and Moonfix looks for that in the game on the SD card.
A pattern that is not there exactly once means "does not fit this game", and the mod is left out.

usage: mods.py <folder with the assembled objects of the US version, see tests/heartgold>"""
import math, os, re, struct, subprocess, sys, tempfile
from elftools.elf.elffile import ELFFile

OBJ = sys.argv[1]
class Mod:
    def __init__(s, n, file, addr0):          # module number: -1 = the main program, else overlay
        s.n, s.file = n, file
        e = ELFFile(open(os.path.join(OBJ, file + '.o'), 'rb')); t = e.get_section_by_name('.text')
        s.secs = {}
        for name in ('.text', '.data', '.rodata'):
            sec = e.get_section_by_name(name)
            if not sec or not sec['sh_size']: continue
            mask = bytearray(b'\1' * sec['sh_size'])
            r = e.get_section_by_name('.rel' + name)
            if r:
                for x in r.iter_relocations():
                    for i in range(4): mask[x['r_offset'] + i] = 0      # calls and addresses differ between languages
            s.secs[name] = (bytes(sec.data()), bytes(mask), e.get_section_index(name))
        s.sym = {y.name: y for y in e.get_section_by_name('.symtab').iter_symbols() if y['st_info']['type'] == 'STT_FUNC' or y.name.startswith('ov01_0220')}
    def func(s, f):
        y = s.sym[f]
        for name, (d, m, i) in s.secs.items():
            if i == y['st_shndx']: return name, y['st_value'] & ~1, y['st_size']
A = lambda *f: [Mod(-1, x, 0) for x in f]
MAIN = {m.file: m for m in A('render_text', 'player_data', 'unk_0205C268', 'unk_0206979C', 'pokemon_full', 'bag_full')}
OV = {n: Mod(n, 'overlay_%02d' % n, 0) for n in (1, 2, 12)}

def e_relocs(m, sec):
    if not hasattr(m, 'rel'):
        e = ELFFile(open(os.path.join(OBJ, m.file + '.o'), 'rb')); r = e.get_section_by_name('.rel' + sec); y = e.get_section_by_name('.symtab')
        m.rel = [(x['r_offset'], y.get_symbol(x['r_info_sym']).name) for x in r.iter_relocations()]
    return m.rel

def asm(src, pad=0):
    with tempfile.TemporaryDirectory() as d:
        open(d + '/a.s', 'w').write('.syntax divided\n.thumb\n' + src.replace(';', '\n') + '\n')
        subprocess.check_call(['arm-none-eabi-as', '-mcpu=arm946e-s', d + '/a.s', '-o', d + '/a.o'])
        subprocess.check_call(['arm-none-eabi-objcopy', '-O', 'binary', '-j', '.text', d + '/a.o', d + '/a.b'])
        return open(d + '/a.b', 'rb').read()

SITES = []      # (module, pattern, mask)
def site(m, f, find, new, nth=0, key=0):
    """In function f, the instructions `find` become `new` (same length). Returns (site, offset, old, new, key)."""
    sec, at, size = m.func(f)
    d, mask, _ = m.secs[sec]
    if '.+?' in find:                       # the distance of the branch: taken from the game
        for k in range(4, 256, 2):
            if asm(find.replace('.+?', '.+%d' % k)) in d[at:at + size]: break
        find, new = find.replace('.+?', '.+%d' % k), new.replace('.+?', '.+%d' % k)
    old, neu = asm(find), asm(new)
    assert len(neu) <= len(old), (f, len(old), len(neu))
    neu += b'\xc0\x46' * ((len(old) - len(neu)) // 2)
    hits = [i for i in range(at, at + size, 2) if d[i:i + len(old)] == old]
    assert len(hits) > nth and all(all(mask[h:h + len(old)]) for h in hits), (f, find, len(hits))
    return pattern(m, sec, hits[nth], len(old)) + (old, neu, key)
def before(m, f, find, new, nth):
    """The same for the call right before `find`: it becomes `new`."""
    sec, at, size = m.func(f); d, mask, _ = m.secs[sec]; old = asm(find)
    hits = [i for i in range(at, at + size, 2) if d[i:i + len(old)] == old]
    p = hits[nth] - 4
    assert d[p + 1] >> 3 == 0x1E and len(asm(new)) == 4 and len(hits) == 2
    return pattern(m, sec, p, 4) + (None, asm(new), 0)
def pattern(m, sec, p, n):
    d, mask, _ = m.secs[sec]
    a, b = p, p + n
    def fits(a, b):
        r = re.compile(b''.join(re.escape(d[i:i + 1]) if mask[i] else b'.' for i in range(a, b)), re.S)
        return len(r.findall(d)) == 1 and sum(mask[a:b]) >= 24
    while not fits(a, b) or b - a < 32:        # grow around the change until only one place fits
        if (p - a) <= (b - p - n) and a >= 2: a -= 2
        else: b += 2
        assert b - a <= 96, (sec, hex(p))
    s = (m.n, d[a:b], mask[a:b])
    if s not in SITES: SITES.append(s)
    return (SITES.index(s), p - a)

MODS = []; GROUPS = []
def group(t): GROUPS.append((len(MODS), t))
# key: the button that switches it in the game, held together with L and R (the numbers of dsmenu/menu7.h).
# late: changes that belong together; switched during a battle, they wait for the next one.
KEYS = ['', 'right', 'left', 'up', 'down', 'A', 'B', 'X', 'Y']
def mod(id, name, help, *parts, on=0, key='', late=0):
    MODS.append((id, name, help, [q for p in parts for q in (p if isinstance(p, list) else [p])], on, KEYS.index(key) | late << 7))

b12, b2, b1 = OV[12], OV[2], OV[1]
rt, pd, wk, dc, pk, bg = (MAIN[x] for x in ('render_text', 'player_data', 'unk_0205C268', 'unk_0206979C', 'pokemon_full', 'bag_full'))

group('3D view')
def view(fov, less, near):
    """The camera of the overworld. Same section of the map, but seen from closer and lower with a wider angle: depth becomes visible.
    Indoor maps have a camera without any perspective; they get one."""
    sec, at, size = '.data', b1.sym['ov01_02206478']['st_value'], 612
    for name, (d, m, i) in b1.secs.items():
        if i == b1.sym['ov01_02206478']['st_shndx']: sec = name
    d = b1.secs[sec][0][at:at + size]
    out, (s, o) = [], pattern(b1, sec, at, 36)
    for i in range(17):
        dist, ax, _, _, _, typ, ang, zn = struct.unpack_from('<ihhhhHHi', d, i * 36)
        f, t = ang * 360 / 65536, -ax * 360 / 65536
        if not (3 < f < 9 and t > 39): continue
        nd = int(dist * math.tan(math.radians(f)) / math.tan(math.radians(fov)))
        nt = max(t - less, 39.0)
        new = struct.pack('<ihhhhHHi', nd, int(round(-nt * 65536 / 360)), 0, 0, 0, 0, int(round(fov * 65536 / 360)), min(zn, near * 4096))
        for k in range(0, 20, 4):
            if new[k:k + 4] != d[i * 36 + k:i * 36 + k + 4]: out.append((s, o + i * 36 + k, d[i * 36 + k:i * 36 + k + 4], new[k:k + 4], 0))
        h = nd / 4096 * math.sin(math.radians(nt))
        ahead = h / math.tan(math.radians(nt - fov)) - nd / 4096 * math.cos(math.radians(nt))
        print('   camera %2d: %6.1f away, %.1f down, %.1f wide -> %6.1f, %.1f, %.1f; sees %.1f tiles ahead' % (i, dist / 4096, t, f, nd / 4096, nt, fov, ahead / 16))
        assert ahead / 16 < 16              # the game keeps 16 tiles in every direction loaded
    return out
mod('view3d', '3D view', 'A lower, closer camera with real perspective: houses, trees and rooms look three-dimensional. Not 3D for the slider.', view(13.4, 6, 150), on=1)
mod('view3dplus', '3D view, strong', 'The same with more depth. Tall buildings can hide a little more of the map.', view(17.6, 9, 80))

group('Pokemon and catching')
# The game has a routine for shiny Pokemon (the red Gyarados). The one for ordinary encounters now goes straight there.
s2, at2, z2 = b2.func('ov02_02247910'); s3, at3, _ = b2.func('ov02_02247A18')
jump = lambda: '.org 0; ldr r3, [sp]; ldr r3, [r3]; b .-%d' % (at3 + 4 - at2)
mod('shiny', 'Always shiny', 'Every wild Pokemon you meet is shiny, legendary ones too, and stays shiny when caught.',
    site(b2, 'ov02_02247A18', 'push {r3, r4, r5, r6, r7, lr}; sub sp, #0x20; str r0, [sp, #0xc]', jump()), on=1, key='left')
mod('ivs', 'Perfect IVs', 'New wild and gift Pokemon have the best values (31) in everything.',
    [before(pk, 'CreateBoxMon', 'mov r1, #0x1f; str r0, [sp, #8]', 'mov r0, #0; mvn r0, r0', n) for n in (0, 1)])
mod('catch', '100% catch rate', 'Every ball catches.', site(b12, 'ov12_02247228', 'cmp r1, #0xff; bcc .+6; mov r5, #4', 'cmp r1, #0xff; nop; mov r5, #4'), key='right')
mod('hatch', 'Eggs hatch at once', 'Eggs in your party hatch after a few steps.',
    site(dc, 'sub_0206CD1C', 'add r1, r4, #1; cmp r1, r0; bne .+?', 'add r1, r4, #1; cmp r1, r0; nop'),
    site(dc, 'sub_0206CD1C', 'cmp r0, r6; bcc .+8; sub r0, r0, r6', 'mov r0, #0'), on=1)

group('Battle')
mod('crit', 'Always critical hits', 'Your attacks always hit critically, those of your opponents never.',
    site(b12, 'ov12_02257C5C', 'cmp r1, #0; bne .+?', 'lsr r1, r7, #1; bcs .+?'), on=1)
mod('onehit', 'One-hit knockout', 'Your attacks do 256 times the damage.',
    site(b12, 'ov12_0223DE4C', 'str r0, [r4, r1]; mov r0, #0; ldr r2, [r4, r1]; mvn r0, r0; mul r0, r2; str r0, [r4, r1]',
         'ldr r2, [r4, #0x64]; lsr r2, r2, #1; bcs .+4; lsl r0, r0, #8; neg r0, r0; str r0, [r4, r1]'), key='A')
mod('hp', 'Your HP never drops', 'In battle, your Pokemon take no damage.',
    site(b12, 'ov12_0223E160', 'add r7, r2, #0; add r5, r4, r0; mov r0, #0xc0; mul r7, r0', 'add r5, r4, r0; mov r7, #0xc0; mul r7, r2; ldr r6, [r5, r7]'),
    site(b12, 'ov12_0223E160', 'ldr r6, [r5, r7]; ldr r3, [r4, r0]; add r1, r3, r6; cmp r1, #0; bgt .+10; neg r1, r6; sub r0, #0x14; str r1, [r4, r0]; b .+6; sub r0, #0x14; str r3, [r4, r0]',
         'ldr r3, [r4, r0]; lsr r1, r2, #1; bcs .+8; asr r1, r3, #31; bic r3, r1; str r3, [r4, r0]; add r1, r3, r6; bgt .+4; neg r3, r6; sub r0, #0x14; str r3, [r4, r0]'), key='B', late=1)
mod('pp', 'PP never drop', 'Moves can be used without end. Your opponents\' too.', site(b12, 'ov12_0224B1FC', 'sub r0, r0, r4; b .+4; mov r0, #0', 'nop; nop; nop'))
def exp(a, b):
    find = 'add r1, r5, #0; add r1, #0x%x; str r0, [r1]; add r0, r5, #0; add r0, #0x%x; ldr r0, [r0]; cmp r0, #0; bne .+?'
    new = 'add r0, #1; mov r1, #%d; lsl r1, r1, #%d; mul r0, r1; add r1, r5, #0; add r1, #0x%%x; str r0, [r1]; b .+?' % (a, b)
    return [site(b12, 'ov12_0223E6A0', find % (x, x), new % x, nth=n) for x, n in ((0x9c, 0), (0xa0, 0), (0x9c, 1))]
for n, a, b in ((3, 3, 0), (10, 10, 0), (100, 100, 0), (1000, 125, 3)):
    mod('exp%d' % n, 'EXP x%d' % n, 'Battles give %d times the experience.' % n + (' The number in the message can be cut off.' if n > 99 else ''), exp(a, b), key='X' if n == 100 else '')

group('Money and items')
g, sadr = pd.func('PlayerProfile_GetMoney')[1], pd.func('PlayerProfile_SetMoney')[1]
assert sadr == g + 4
_sec, _a, _z = pd.func('PlayerProfile_GetMoney'); pd.sym['money'] = {'st_value': _a, 'st_size': 24, 'st_shndx': pd.sym['PlayerProfile_GetMoney']['st_shndx']}
mod('money', 'Money always full', 'Kept at 999,999. Stays in your save.',
    site(pd, 'money', 'ldr r0, [r0, #0x14]; bx lr; ldr r2, [pc, #0xc]; cmp r1, r2', 'ldr r1, [pc, #0x10]; str r1, [r0, #0x14]; add r0, r1, #0; bx lr'), on=1)
mod('items', 'Items never run out', 'Balls, TMs, Rare Candies and all others stay in the bag. Switch it off when a story character should take an item from you.',
    site(bg, 'Bag_TakeItem', 'ldrh r1, [r0, #2]; sub r1, r1, r5; strh r1, [r0, #2]', 'ldrh r1, [r0, #2]; nop; strh r1, [r0, #2]'), key='Y')

group('World and comfort')
def quick():
    """Task_GetExp raises one level at a time: bar, animation, message, table of values, moves, and again.
    Now it raises all levels at once, shows that once, and then goes through the moves of every level passed.
    The added code lies where three states were that are no longer reached (the questions after saying no to a move)."""
    m, f = b12, 'ov12_02245898'
    sec, at, size = m.func(f)
    d, mask, _ = m.secs[sec]
    L = lambda a: a - 0x02245898                # addresses of the US version, only to name places inside this function
    table, cave, end = L(0x0224595E), L(0x022461BE), L(0x0224625A)
    s, o = pattern(m, sec, at + table, 40)      # the table of states: unlike any other place
    o -= table
    src = '''
s18:    mov r0, #0x14
        b go
s24:    mov r0, #0x1e
        b go
s31:    mov r0, #0xf
go:     add sp, #0xd8
        str r0, [r4, #0x28]
        pop {r3, r4, r5, r6, r7, pc}
@ r6 = the Pokemon, r4 = the task's data. [r4, #0x4c] = the level whose moves have been offered
all:    push {r7, lr}
        mov r7, #0
        add r0, r6, #0
        mov r1, #0xa1
        mov r2, #0
        CALL get
        str r0, [r4, #0x4c]
1:      add r0, r6, #0
        CALL up
        cmp r0, #0
        beq 2f
        mov r7, #1
        b 1b
2:      add r0, r7, #0
        pop {r7, pc}
learn:  push {r5, r7, lr}
        sub sp, #8
        add r7, r2, #0
        add r0, r6, #0
        mov r1, #0xa1
        mov r2, #0
        CALL get
        str r0, [sp]
1:      mov r5, #0
        ldr r0, [r4, #0x4c]
        add r0, #1
        str r0, [sp, #4]
        ldr r1, [sp]
        cmp r0, r1
        bgt 2f
        add r2, sp, #4
        bl level
        add r0, r6, #0
        add r1, r4, #0
        add r1, #0x38
        add r2, r7, #0
        CALL try
        add r5, r0, #0
        mov r2, sp
        bl level
        cmp r5, #0
        bne 2f
        str r5, [r4, #0x38]
        ldr r0, [sp, #4]
        str r0, [r4, #0x4c]
        b 1b
2:      add r0, r5, #0
        add sp, #8
        pop {r5, r7, pc}
level:  push {lr}
        add r0, r6, #0
        mov r1, #0xa1
        CALL set
        pop {pc}
'''
    calls = {}                                  # the calls in the game's own code whose targets are reused
    for off in range(0, size - 4, 2):
        for r in e_relocs(m, sec):
            if r[0] == at + off: calls.setdefault(r[1], off)
    from_ = dict(get=calls['GetMonData'], set=calls['SetMonData'], up=calls['sub_02070DB4'])
    from_['try'] = calls['MonTryLearnMoveOnLevelUp']
    n, fixes, names, lines = 0, [], [], []
    for l in src.split('\n'):
        c = re.search(r'CALL (\w+)', l)
        if c: names.append(c.group(1)); l = l[:c.start()] + 'fix%d: .short 0xF000, 0xF800' % n; n += 1
        lines.append(l)
    with tempfile.TemporaryDirectory() as t:
        open(t + '/a.s', 'w').write('.syntax divided\n.thumb\n' + '\n'.join(lines) + '\n')
        subprocess.check_call(['arm-none-eabi-as', '-mcpu=arm946e-s', t + '/a.s', '-o', t + '/a.o'])
        subprocess.check_call(['arm-none-eabi-ld', '-Ttext=0', '--entry=0', t + '/a.o', '-o', t + '/a.elf'])
        E = ELFFile(open(t + '/a.elf', 'rb'))
        code = E.get_section_by_name('.text').data(); lab = {y.name: y['st_value'] & ~1 for y in E.get_section_by_name('.symtab').iter_symbols()}
    code = code[:lab['level'] + 14]
    assert len(code) <= end - cave, (len(code), end - cave)
    fixes = [(lab['fix%d' % i], o + from_[x]) for i, x in enumerate(names)]
    def bl(a, b): v = (b - a - 4) >> 1; return struct.pack('<HH', 0xF000 | (v >> 11 & 0x7FF), 0xF800 | (v & 0x7FF))
    parts = []
    for state, l in ((18, 's18'), (24, 's24'), (31, 's31')):
        p = table + 2 * state
        parts.append((s, o + p, d[at + p:at + p + 2], struct.pack('<h', cave + lab[l] - table - 2), 0))
    head = d[at + cave:at + cave + 12]
    assert all(mask[at + cave:at + cave + 12])
    parts.append((s, o + cave, head, code, 0, fixes))
    for x, l in (('up', 'all'), ('try', 'learn')): parts.append((s, o + from_[x], None, bl(from_[x], cave + lab[l]), 0))
    two = d.index(asm('mov r0, #2; str r0, [sp, #0xd0]; mov r0, #0x50'), at, at + size) - at      # room for +100 and more in the table of values
    parts.append((s, o + two, d[at + two:at + two + 2], asm('mov r0, #3'), 0))
    return parts
mod('nowild', 'No wild Pokemon', 'Grass, caves and water are empty: walk without a single battle. Trainers, fishing, headbutting trees and Pokemon you can see stay.',
    site(b2, 'ov02_02246C8C', 'cmp r0, #3; bhi .+?', 'cmp r0, #3; nop'), key='up')
mod('quick', 'Fast level-ups', 'All levels at once, with one animation. Then you choose for each new move: learn it or not. No more questions after "no".', quick(), on=1, late=1)
hold = lambda m, f: site(m, f, 'ldr r1, [r0, #0x48]', 'ldr r1, [r0, #0x44]')
mod('skip', 'Hold A to skip texts', 'Texts and level-up windows run through while you hold A. Let go to read or to choose.',
    hold(rt, 'sub_02002220'), hold(b12, 'ov12_0223E2F0'),
    site(b12, [f for f in b12.sym if b12.func(f) and b12.func(f)[1] <= 0x02245F4A - 0x022378C0 < b12.func(f)[1] + b12.func(f)[2]][0], 'ldr r1, [r0, #0x48]', 'ldr r1, [r0, #0x44]'), on=1)
mod('walls', 'Walk through walls', 'While you hold R. Do not save inside a wall.', site(wk, 'sub_0205DA34', 'add r0, r4, #0; pop {r3, r4, r5, r6, r7, pc}', 'mov r0, #0; pop {r3, r4, r5, r6, r7, pc}', key=0x100), key='down')

NOTES = [
    ('view3d', 'view3dplus', 1, 'Both set the camera: only one can work.'),
    ('nowild', 'shiny', 0, 'Without wild Pokemon there is nothing shiny to meet: switch one of them off while you play.'),
    ('shiny', 'onehit', 0, 'One-hit knockout can finish a shiny before you catch it.'),
    ('catch', 'onehit', 0, 'One-hit knockout leaves nothing to catch: throw the ball first.'),
    ('crit', 'onehit', 0, 'Critical hits make no difference with one-hit knockouts.'),
] + [('exp%d' % a, 'exp%d' % b, 1, 'Both change the experience: only one can work.') for a, b in ((3, 10), (3, 100), (3, 1000), (10, 100), (10, 1000), (100, 1000))]
ix = {m[0]: i for i, m in enumerate(MODS)}
def team(id):                          # mods that exclude each other
    t = {id}
    for _ in MODS:
        for a, b, h, _t in NOTES:
            if h and {a, b} & t: t |= {a, b}
    return 1 + min(ix[x] for x in t) if len(t) > 1 else 0
for m in MODS: assert len(m[1]) < 24, m[1]
span = lambda m: [(SITES[s][1], o, o + len(b)) for s, o, a, b, k, *_ in m[3]]
for i, a in enumerate(MODS):           # nothing overlaps unless it is listed
    for b in MODS[i + 1:]:
        hit = any(x[0] == y[0] and x[1] < y[2] and y[1] < x[2] for x in span(a) for y in span(b))
        assert hit <= any({a[0], b[0]} == {n[0], n[1]} and n[2] for n in NOTES), (a[0], b[0])

o = ['// Made by mods.py. Do not edit.', '#pragma once', '#include <stdint.h>',
     'typedef struct { int8_t module; uint8_t n; const uint8_t *is, *mask; } HgSite;              // module: -1 = main program, else overlay',
     'typedef struct { uint8_t site, n; int16_t at; uint16_t key; uint8_t known, fixes; const uint8_t *was, *now; const int16_t (*fix)[2]; } HgPart;   // known: length of was; fix: calls in now, and the calls in the game whose targets they take',
     'typedef struct { const char *id, *name, *help; const HgPart *part; uint8_t parts, on, combo, group; } HgMod;   // combo: as in dsmenu/menu7.h; group: only one of these can be on',
     'typedef struct { uint8_t a, b, hard; const char *why; } HgClash;', 'typedef struct { uint8_t first; const char *name; } HgGroup;']
hx = lambda b: ','.join('0x%02x' % x for x in b)
q = lambda s: '"%s"' % s.replace('"', '\\"')
for i, (n, d, m) in enumerate(SITES): o.append('static const uint8_t hs%d[] = {%s}, hm%d[] = {%s};' % (i, hx(d[j] if m[j] else 0 for j in range(len(d))), i, hx(m)))
o.append('#define HG_SITES %d\nstatic const HgSite HG_SITE[HG_SITES] = {' % len(SITES))
o += ['\t{ %d, %d, hs%d, hm%d },' % (n, len(d), i, i) for i, (n, d, m) in enumerate(SITES)] + ['};']
for i, m in enumerate(MODS):
    for j, p in enumerate(m[3]): o.append(('static const uint8_t hw%d_%d[] = {%s};\n' % (i, j, hx(p[2])) if p[2] else '') + 'static const uint8_t hn%d_%d[] = {%s};' % (i, j, hx(p[3])) + ('\nstatic const int16_t hf%d_%d[][2] = {%s};' % (i, j, ', '.join('{%d,%d}' % x for x in p[5])) if len(p) > 5 else ''))
    o.append('static const HgPart hp%d[] = { %s };' % (i, ', '.join('{ %d, %d, %d, 0x%X, %d, %d, %s, hn%d_%d, %s }' % (p[0], len(p[3]), p[1], p[4], len(p[2] or b''), len(p[5]) if len(p) > 5 else 0, 'hw%d_%d' % (i, j) if p[2] else '0', i, j, 'hf%d_%d' % (i, j) if len(p) > 5 else '0') for j, p in enumerate(m[3]))))
o.append('#define HG_MODS %d\nstatic const HgMod HG_MOD[HG_MODS] = {' % len(MODS))
o += ['\t{ %s, %s, %s, hp%d, %d, %d, 0x%02X, %d },' % (q(m[0]), q(m[1]), q(m[2]), i, len(m[3]), m[4], m[5], team(m[0])) for i, m in enumerate(MODS)]
o.append('};\n#define HG_CLASHES %d\nstatic const HgClash HG_CLASH[HG_CLASHES] = {' % len(NOTES))
o += ['\t{ %d, %d, %d, %s },' % (ix[a], ix[b], h, q(t)) for a, b, h, t in NOTES]
o.append('};\n#define HG_GROUPS %d\nstatic const HgGroup HG_GROUP[HG_GROUPS] = { %s };' % (len(GROUPS), ', '.join('{ %d, %s }' % (n, q(t)) for n, t in GROUPS)))
open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'mods.h'), 'w').write('\n'.join(o) + '\n')
print('%d mods, %d patterns' % (len(MODS), len(SITES)))
