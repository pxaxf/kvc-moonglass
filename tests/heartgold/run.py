"""Runs the cheats through the cheat engine of nds-bootstrap and then the changed game functions, in an ARM emulator.
run.py <build folder> <cheat_engine.bin> <hg_tool> <twlparse>"""
import json, re, os, shutil, struct, subprocess, sys
from unicorn import *
from unicorn.arm_const import *
T, ENG, TOOL, TWL = sys.argv[1:]; T_ = T
J = json.load(open(T + '/sym.json')); S = J['sym']; STUB = {a: n for n, a in J['stubs'].items() if a >> 16 == 0x239 and not re.match('g[A-Z]|_0', n)}
IMG = {int(m): (lo, open('%s/m%s.bin' % (T, m), 'rb').read()) for m, lo in J['img'].items()}
CARD = '/tmp/hgcard'
def cheats(*ids):
    shutil.rmtree(CARD, ignore_errors=True); os.makedirs(CARD + '/_nds/TWiLightMenu/extras'); shutil.copy(T + '/us.nds', CARD + '/us.nds')
    subprocess.check_output([TOOL, CARD, *ids])
    subprocess.check_output(['setarch', '-R', TWL, CARD + '/_nds/TWiLightMenu/extras/usrcheat.dat', CARD + '/us.nds', CARD + '/c.bin'])
    return open(CARD + '/c.bin', 'rb').read()
W = 0x02300000; CTX = 0x02310000; STACK = 0x022FFF00; END = 0x03000000
class DS:
    def __init__(s, *ids, keys=0x3FF, battle=False):
        u = s.u = Uc(UC_ARCH_ARM, UC_MODE_ARM); u.ctl_set_cpu_model(UC_CPU_ARM_946)
        u.mem_map(0x02000000, 0x400000); u.mem_map(0x03000000, 0x10000); u.mem_map(0x03800000, 0x10000); u.mem_map(0x04000000, 0x1000)
        for m in (-1, 12) if battle else (-1, 1, 2): u.mem_write(*IMG[m])       # overlay 2 and 12 share their memory
        s.st = {}; s.log = []
        for a in STUB: u.mem_write(a, b'\x70\x47')
        u.hook_add(UC_HOOK_CODE, s.hook)
        s.engine = open(ENG, 'rb').read(); s.data = cheats(*ids) if ids else b'\0\0\0\xCF'
        u.mem_write(0x03800000, s.engine[:0x3E8 + 4]); u.mem_write(0x03800000 + s.cheat_at(), s.data + b'\0' * 16)
        s.key(keys); s.tick()
    def key(s, k, xy=0x7F): s.u.mem_write(0x04000130, struct.pack('<H', k)); s.u.mem_write(0x04000136, struct.pack('<H', xy))
    def press(s, *b, n=10):            # hold L, R and the button, let go
        bit = dict(A=0, B=1, SELECT=2, START=3, right=4, left=5, up=6, down=7, R=8, L=9); k, xy = 0x3FF, 0x7F
        for x in b: k, xy = (k, xy & ~{'X': 1, 'Y': 2}[x]) if x in 'XY' else (k & ~(1 << bit[x]), xy)
        s.key(k, xy); [s.tick() for _ in range(n)]; s.key(0x3FF); s.tick()
    def on(s):                         # what the table in the game's memory says
        t = 0x03800000 + s.cheat_at() + 8; b = bytes(s.u.mem_read(t, 20 + 32 * 40)); assert b[4:12] == b'KvCMods1'
        return [b[20 + 32 * i:44 + 32 * i].split(b'\0')[0].decode() for i in range(b[12]) if b[44 + 32 * i]]
    def tick(s):                       # one picture: nds-bootstrap runs the engine on the ARM7
        u = s.u
        u.reg_write(UC_ARM_REG_CPSR, 0x1F); u.reg_write(UC_ARM_REG_SP, 0x0380F000); u.reg_write(UC_ARM_REG_LR, END)
        u.emu_start(0x03800004, END, count=200000)
        assert u.reg_read(UC_ARM_REG_PC) == END
        u.ctl_flush_tb()
    def cheat_at(s): return s.engine.rindex(struct.pack('<I', 0xCF000000))
    def hook(s, u, a, n, d):
        if a in STUB or a in s.st:
            f = STUB.get(a); g = s.st.get(a, s.st.get(f))
            r = [u.reg_read(x) for x in (UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_R3)]
            v = g(*r) if g else 0
            s.log.append((f or hex(a), r))
            if isinstance(v, tuple): u.reg_write(UC_ARM_REG_R1, v[1] & 0xFFFFFFFF); v = v[0]
            u.reg_write(UC_ARM_REG_R0, (v or 0) & 0xFFFFFFFF)
            u.reg_write(UC_ARM_REG_PC, u.reg_read(UC_ARM_REG_LR))
    def at(s, name, g):                # name now answers g(...), called from its own module or another
        s.st[name] = g
        if name in S: s.st[S[name] & ~1] = g
    def call(s, f, *a):
        u = s.u; a = list(a) + [0] * 4
        for r, v in zip((UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_R3), a): u.reg_write(r, v & 0xFFFFFFFF)
        u.mem_write(STACK, b''.join(struct.pack('<I', v & 0xFFFFFFFF) for v in a[4:]))
        u.reg_write(UC_ARM_REG_SP, STACK); u.reg_write(UC_ARM_REG_LR, END | 1); s.log = []
        try: u.emu_start((S[f] if isinstance(f, str) else f) | 1, END, count=2000000)
        except UcError: print('stopped at %08X after' % u.reg_read(UC_ARM_REG_PC), s.log[-4:]); raise
        assert u.reg_read(UC_ARM_REG_PC) == END, hex(u.reg_read(UC_ARM_REG_PC))
        assert u.reg_read(UC_ARM_REG_SP) == STACK, 'stack'
        return u.reg_read(UC_ARM_REG_R0)
    def r(s, a, f='<i'): return struct.unpack(f, bytes(s.u.mem_read(a, struct.calcsize(f))))[0]
    def w(s, a, v, f='<i'): s.u.mem_write(a, struct.pack(f, v))
div = lambda a, b, *_: (a // b, a % b)
ok = 0
def check(what, got, want):
    global ok
    assert got == want, '%s: got %r, expected %r' % (what, got, want)
    ok += 1; print('  %-62s %s' % (what, got))

# Nothing chosen: the game's memory stays as it is
def memory(battle, *m):
    d = DS(*m, battle=battle); d.tick(); return {k: bytes(d.u.mem_read(IMG[k][0], len(IMG[k][1]))) for k in ((-1, 12) if battle else (-1, 1, 2))}
check('no cheats: memory unchanged', all(v == IMG[k][1] for b in (False, True) for k, v in memory(b).items()), True)
MAINLY = ['ivs', 'hatch', 'money', 'items', 'skip', 'walls']; FIELD = ['view3d', 'shiny', 'nowild']; BATTLE = ['quick', 'catch', 'crit', 'onehit', 'hp', 'pp', 'exp100']
al = MAINLY + FIELD + BATTLE
check('all together: outside, only the mods for outside act', memory(False, *al) == memory(False, *MAINLY, *FIELD), True)
check('all together: in battle, only the mods for battles act', memory(True, *al) == memory(True, *MAINLY, *BATTLE), True)

def money(*m):
    d = DS(*m); d.w(W + 0x14, 500); got = d.call('PlayerProfile_GetMoney', W); d.call('PlayerProfile_SubMoney', W, 300); return got, d.call('PlayerProfile_GetMoney', W)
check('money without mod: 500, after spending 300', money(), (500, 200)); check('money full', money('money'), (999999, 999999))

def crit(who, *m):
    d = DS(*m, battle=True); d.at('_s32_div_f', lambda a, b, *_: (a // max(b, 1), 5)); 
    for f in ('ov12_022555EC', 'ov12_02257E74', 'ov12_0223BD98', 'ov12_02252834', 'ov12_022527CC'): d.at(f, lambda *a: 0)
    return d.call('ov12_02257C5C', W, CTX, who, 1 - who, 0, 0)
check('critical, unlucky roll: you, opponent', (crit(0), crit(1)), (1, 1)); check('  with mod', (crit(0, 'crit'), crit(1, 'crit')), (2, 1))

def exp(share, *m):
    d = DS(*m, battle=True); d.at('_s32_div_f', div); d.at('GetMonBaseStat', lambda *a: 70); d.at('GetPartyCount', lambda *a: 1)
    d.at('ov12_02257E74', lambda *a: 0x33 if share else 0)
    for f in ('ov12_0223A7E0', 'ov12_0223A7F4', 'ov12_0223A880', 'ov12_02245508', 'ov12_022454E8'): d.at(f, lambda *a: 0)
    d.at('MaskOfFlagNo', lambda *a: 1); d.at('GetMonData', lambda *a: 1); d.at('ov12_0223A7E8', lambda *a: W); d.w(W + 0x195, 1, '<B')
    d.w(CTX + 0x74, 1); d.w(CTX + 0xa4, 1); d.w(CTX + 0xC0 + 0x2D74, 20, '<B')
    d.call('ov12_0223E6A0', W, CTX); return d.r(CTX + 0x9c), d.r(CTX + 0xa0)
check('EXP: normal, with EXP Share', (exp(0), exp(1)), ((200, 0), (100, 100)))
for n in (3, 10, 100, 1000): check('  x%d' % n, (exp(0, 'exp%d' % n), exp(1, 'exp%d' % n)), (((200 + 1) * n, 0), (101 * n, 101 * n)))

def hurt(who, hp, dmg, *m):
    d = DS(*m, battle=True); d.at('ov12_0224768C', lambda *a: who); 
    for f in ('ov12_02245508', 'ov12_022454E8', 'ov12_02250C40'): d.at(f, lambda *a: 0)
    b = CTX + who * 0xC0; d.w(b + 0x2D8C, hp); d.w(b + 0x2D90, 100); d.w(CTX + 0x215C, dmg)
    d.call('ov12_0223E160', W, CTX); return d.r(b + 0x2D8C), d.r(CTX + 0x2148), d.r(CTX + 0x164 + who * 4)
C = [(w, h, x) for w in (0, 1, 2, 3) for h, x in ((50, -20), (50, -70), (50, 20), (90, 30), (50, -50))]
plain = [hurt(*c) for c in C]
check('HP: you hit for 20 / 70 of 50, healed 20', plain[:3], [(30, -20, 20), (0, -50, 50), (70, 20, 0)])
mod = [hurt(*c, 'hp') for c in C]
check('  with mod', mod[:3], [(50, 0, 0), (50, 0, 0), (70, 20, 0)])
check('  opponents and healing as before', all(a == b for c, a, b in zip(C, plain, mod) if c[0] & 1 or c[2] > 0), True)

def hit(who, *m):
    d = DS(*m, battle=True); d.w(CTX + 0x64, who); d.w(CTX + 0x2144, 30); d.at('ov12_02257C30', lambda *a: 30)
    for f in ('ov12_02245508', 'ov12_0223DCE0'): d.at(f, lambda *a: 0)
    d.call('ov12_0223DE4C', W, CTX); return d.r(CTX + 0x2144)
check('damage 30: you, opponent', (hit(0), hit(1)), (-30, -30)); check('  one-hit knockout', (hit(0, 'onehit'), hit(1, 'onehit'), hit(2, 'onehit')), (-7680, -30, -7680))

def pp(who, *m):
    d = DS(*m, battle=True); d.at('ov12_02251C60', lambda *a: 0); saved = []; d.at('ov12_02250C40', lambda a, b, c, _: saved.append(c))
    for f in ('ov12_022454E8', 'ov12_022527CC', 'ov12_0223A7E0', 'ov12_0223AB1C', 'ov12_02253178', 'ov12_022581D4'): d.at(f, lambda *a: 0)
    d.w(CTX + 0x64, who); d.w(CTX + 0x6c, 1 - who); d.w(CTX + who * 0xC0 + 0x2D6C, 15, '<B'); d.call('ov12_0224B1FC', W, CTX); return d.r(CTX + who * 0xC0 + 0x2D6C, '<B'), saved
check('PP 15 after one attack: you, opponent', (pp(0), pp(1)), ((14, [0]), (14, [1]))); check('  with mod', (pp(0, 'pp'), pp(1, 'pp')), ((15, [0]), (15, [1])))

# The whole level-up, with the game's own routine. A Pokemon goes from level 5 to `to`; four moves are known.
LEARN = {5: [1], 6: [101], 7: [102, 103], 9: [104], 12: [101], 20: [105], 60: [106]}
def levelup(to, answers, *m, known=(1, 2, 3, 4), frames=20000):
    d = DS(*m, battle=True); T = W + 0x1000; M = W + 0x2000
    mon = {0xa1: 5, 8: to, 0xa3: 20, 6: 0, 5: 25, **{0x36 + i: v for i, v in enumerate(known)}, **{0x42 + i: 10 for i in range(4)}}
    ev = []; ans = list(answers)
    body = re.search(r'func_start ov12_02245898\n.*?func_end', open(T_ + '/ov12.s').read(), re.S).group(0)
    for f in set(re.findall(r'\tbl ([a-zA-Z]\w+)', body)): d.at(f, lambda *a: 0)
    d.at('GetMonData', lambda p, w, *_: mon.get(w, mon[0xa1] * 2)); d.at('SetMonData', lambda p, w, v, _: mon.__setitem__(w, d.r(v, '<B')))
    def up(*a):
        if mon[0xa1] < mon[8]: mon[0xa1] += 1; return 1
        return 0
    def learn(p, ix, mv, _):
        l = [(lv, x) for lv in sorted(LEARN) for x in LEARN[lv]]; i = d.r(ix)
        while i < len(l) and l[i][0] != mon[0xa1]: i += 1
        d.w(ix, i + (i < len(l)))
        if i >= len(l): return 0
        d.w(mv, l[i][1], '<H')
        if l[i][1] in [mon[0x36 + k] for k in range(4)]: return 0xFFFE
        for k in range(4):
            if not mon[0x36 + k]: mon[0x36 + k] = l[i][1]; return l[i][1]
        return 0xFFFF
    d.at('sub_02070DB4', up); d.at('MonTryLearnMoveOnLevelUp', learn)
    d.at('ov12_0223A834', lambda *a: 1); d.at('ov12_0223A880', lambda *a: M); d.at('MaskOfFlagNo', lambda *a: 1); d.at('ov12_0223A7E0', lambda *a: 1)
    d.at('ov12_0224ED48', lambda *a: 1); d.at('sub_02020094', lambda *a: 0); d.at('sub_02025358', lambda *a: 1)
    d.at('AllocFromHeap', lambda *a: ev.append('alloc') or W + 0x3000); d.at('FreeToHeap', lambda *a: ev.append('free'))
    d.at('ov12_02263564', lambda *a: ev.append('bar')); d.at('ov12_0226399C', lambda *a: ev.append('animation'))
    d.at('ov12_0226337C', lambda a, b, c, t: ev.append('ask %X' % t)); d.at('ov12_02263D14', lambda a, b, mv, sl: ev.append('screen for %d' % mv))
    d.at('ov12_0223C494', lambda a, b, msg, _: ev.append('text %X %d' % (d.r(msg + 2, '<H'), d.r(msg + 8))) or 0)
    d.at('MonSetMoveInSlot', lambda p, mv, sl, _: mon.__setitem__(0x36 + sl, mv)); d.at('_s32_div_f', div)
    def answer(*a):
        v = ans[0][0]; ans[0][1] -= 1
        if not ans[0][1]: ans.pop(0)
        return v
    d.at('ov12_0225682C', answer)
    d.w(T, W); d.w(T + 4, CTX); d.w(T + 0x28, 3); d.w(CTX + 0xa4, 1); d.w(CTX + 0x2300, 2, '<B')                    # "forget the second move"
    n = 0
    while d.r(T + 0x28) not in (0x25, 0x26):
        d.call('ov12_02245898', W, T); n += 1; assert n < frames, (d.r(T + 0x28), ev[-6:])
    assert ev.count('alloc') == ev.count('free'), 'memory'
    return dict(level=mon[0xa1], moves=[mon[0x36 + k] for k in range(4)], animations=ev.count('animation'), texts=sum(e.startswith('text') for e in ev), asked=[e for e in ev if e.startswith('ask')], screens=[int(e.split()[-1]) for e in ev if e.startswith('screen')], bars=ev.count('bar'), steps=n)
NO, YES = [0xFF, 2], [1, 2]                                                     # each answer is read twice
old_no = [NO, YES]; pick = [[1, 2]]
a = levelup(20, [x[:] for x in (YES, [1, 2], NO, YES, NO, YES, NO, YES, NO, YES)])
b = levelup(20, [x[:] for x in (YES, [1, 2], NO, NO, NO, NO)], 'quick')
check('level 5 to 20: level, moves (one learned, others refused)', (a['level'], a['moves']), (20, [1, 101, 3, 4]))
check('  with mod: same', (b['level'], b['moves']), (20, [1, 101, 3, 4]))
check('  animations, texts', ((a['animations'], a['texts']), (b['animations'], b['texts'])), ((15, 38), (1, 8)))
check('  questions', (len(a['asked']), len(b['asked'])), (9, 5))
check('  steps of the routine', (a['steps'], b['steps'] < a['steps'] / 4), (a['steps'], True))
b = levelup(100, [x[:] for x in [YES, [1, 2]] * 7], 'quick'); check('  5 to 100, every move accepted', (b['level'], b['animations'], b['screens']), (100, 1, b['screens'])); print('     moves offered in order:', b['screens'])
b = levelup(7, [], 'quick', known=(1, 0, 0, 0)); check('  empty places are filled without questions', (b['level'], b['moves'], b['asked']), (7, [1, 101, 102, 103], []))
b = levelup(5, [], 'quick'); check('  no new level: nothing extra', (b['level'], b['animations'], b['texts'], b['bars']), (5, 0, 0, 1))
b = levelup(100, [x[:] for x in [NO] * 7], 'quick', 'skip'); check('  5 to 100, every move refused, together with the skipper', (b['level'], b['moves'], len(b['asked'])), (100, [1, 2, 3, 4], 7))

def ball(*m):
    d = DS(*m, battle=True); d.at('ov12_0223A7E0', lambda *a: 0); d.at('ov12_0223BD98', lambda *a: 0xFFFF); d.at('_u32_div_f', lambda a, b, *_: div(a, max(b, 1))); d.at('_s32_div_f', div)
    d.at('GetMonBaseStat', lambda *a: 3); d.at('ov12_02252060', lambda *a: 0); d.w(CTX + 0x128, 4); d.w(0x040002B4, 0x100); d.w(CTX + 0x6c, 1); d.w(CTX + 0xC0 + 0x2D8C, 100); d.w(CTX + 0xC0 + 0x2D90, 100)
    return d.call('ov12_02247228', W, CTX)
check('ball shakes for a legendary with full HP', ball(), 0); check('  with mod (4 = caught)', ball('catch'), 4)

def shiny(*m):
    d = DS(*m); made = []
    d.at('AllocMonZeroed', lambda *a: W + 0x400); d.at('LCRandom', lambda *a: 0x1234); d.at('_s32_div_f', div); d.at('GetMonBaseStat', lambda *a: 127)
    d.at('GenerateShinyPersonality', lambda o, *a: made.append(('shiny for', o)) or 0x55667788); d.at('CreateMonWithNature', lambda *a: made.append(('ordinary', a[1], a[2])))
    d.at('ov02_02247B', lambda *a: 1)
    def create(m_, sp, lv, iv):
        q = d.u.reg_read(UC_ARM_REG_SP); made.append(('create', sp, lv, iv) + struct.unpack('<4I', bytes(d.u.mem_read(q, 16))))
    d.at('CreateMon', create)
    d.w(W, 0x0BAD1234)                                     # the player's number, first in the encounter's data
    d.at(next(k for k in S if k.startswith('ov02_') and k == ADD), lambda *a: made.append(('added', a[0], a[1])) or 1)
    d.call('ov02_02247A18', 25, 7, 1, 0, W, W + 0x800, W + 0xC00); return made
import re
ADD = re.findall(r'bl (ov02_\w+)', re.search(r'func_start ov02_02247910\n.*?func_end', open(T + '/ov02.s').read(), re.S).group(0))[-1]
a, b = shiny(), shiny('shiny')
check('wild Pikachu, level 7', a[0], ('ordinary', 25, 7))
check('  with mod', b, [('shiny for', 0x0BAD1234), ('create', 25, 7, 32, 1, 0x55667788, 1, 0x0BAD1234), ('added', 1, W)])

def ivs(*m):
    d = DS(*m); got = {}; d.at('InitBoxMonMoveset', lambda *a: 0); d.at('GetBoxMonGender', lambda *a: 0); d.at('LCRandom', lambda *a: 0x1234); d.at('GetMonExpBySpeciesAndLevel', lambda *a: 0)
    d.at('SetBoxMonData', lambda p, w, v, _: got.__setitem__(w, d.r(v)) if v and 0x02000000 <= v < 0x02400000 else None); d.at('GetMonBaseStat', lambda *a: 0)
    d.call('CreateBoxMon', W, 25, 7, 32, 1, 77, 1, 5); return [got.get(k) for k in range(0x46, 0x4C)]
check('IVs, random', ivs(), [20, 17, 4, 20, 17, 4]); check('  with mod', ivs('ivs'), [31] * 6)

def egg(steps, *m):
    d = DS(*m); left = [20]; cyc = [0]
    d.at('Sav2_DayCare_GetEggCycleCounter', lambda *a: cyc[0]); d.at('Sav2_DayCare_SetEggCycleCounter', lambda a, v, *_: cyc.__setitem__(0, v)); d.at('Sav2_DayCare_HasEgg', lambda *a: 1)
    d.at('GetPartyCount', lambda *a: 1); d.at('GetPartyMonByIndex', lambda *a: W); d.at('sub_0206CCD8', lambda *a: 255); d.at('sub_0206CB34', lambda *a: 1); d.at('GetBoxMonData', lambda *a: 0); d.at('sub_0206C1C8', lambda *a: 0)
    d.at('GetMonData', lambda p, w, *_: {0x4c: 1, 3: 0, 9: left[0]}[w]); d.at('SetMonData', lambda p, w, v, _: left.__setitem__(0, d.r(v)))
    for i in range(1, steps + 1):
        if d.call('sub_0206CD1C', W, W, W): return i
check('egg with 20 cycles hatches after steps', egg(6000), 255 * 21); check('  with mod', egg(100, 'hatch'), 2)

def take(*m):
    d = DS(*m); d.w(W + 0x800, 4, '<H'); d.w(W + 0x802, 5, '<H'); d.at('Bag_GetItemSlotForRemove', lambda *a: W + 0x800)
    for f in ('Bag_GetItemPocket', 'PocketCompaction'): d.at(f, lambda *a: 0)
    return d.call('Bag_TakeItem', W, 4, 1, 0), d.r(W + 0x802, '<H')
check('5 balls, one thrown', take(), (1, 4)); check('  with mod', take('items'), (1, 5))

def text(held, new, *m):
    d = DS(*m); g = J['stubs']['gMain']; d.w(g + 0x44, held); d.w(g + 0x48, new); return d.call('sub_02002220')
check('text goes on: A pressed, A held', (text(1, 1), text(1, 0), text(0, 0)), (1, 0, 0)); check('  with mod', (text(1, 1, 'skip'), text(1, 0, 'skip'), text(0, 0, 'skip')), (1, 1, 0))
def wait(held, *m):
    d = DS(*m, battle=True); g = J['stubs']['gMain']; d.w(g + 0x44, held); d.w(g + 0x48, 0); d.at('ov12_022454E8', lambda *a: 30); d.at('ov12_0223A7E0', lambda *a: 0); d.at('ov12_02245508', lambda *a: 0)
    n = 0
    while True:
        d.call('ov12_0223E2F0', W, CTX); n += 1
        if d.r(CTX + 0xF0) == 0: return n
check('pictures a battle text waits: A held, not held', (wait(1), wait(0)), (31, 31)); check('  with mod', (wait(1, 'skip'), wait(0, 'skip')), (1, 31))

def wall(d):
    d.at('sub_0205DAA8', lambda *a: 0)
    for f in ('sub_0205DBF4', 'sub_0205DB68', 'sub_0205DCA0', 'sub_0205DCFC'): d.at(f, lambda *a: 1)
    d.at('sub_0205DAA8', lambda *a: 0xE); return d.call('sub_0205DA34', W, W, 1)
d = DS(); check('wall in the way', wall(d) != 0, True)
d = DS('walls'); r = [wall(d) != 0]
for k in (0x3FF & ~0x100, 0x3FF & ~0x100, 0x3FF, 0x3FF): d.key(k); d.tick(); r.append(wall(d) != 0)
check('  with mod: R not held, held, held, let go', r, [True, False, False, True, True])

def cam(i, *m):
    d = DS(*m); got = []
    def init(t, dist, ang, fov):
        got.extend([round(dist / 4096), round(-struct.unpack('<h', bytes(d.u.mem_read(ang, 2)))[0] * 360 / 65536, 1), round(fov * 360 / 65536, 1), d.r(d.u.reg_read(UC_ARM_REG_SP)) & 0xFF])
    for n in [x for x in J['stubs']]:
        if n == CAM[0]: d.at(n, init)
        if n == CAM[1]: d.at(n, lambda a, b, *_: got.append(a // 4096))
    d.at('Camera_New', lambda *a: W + 0x100); d.at(CAM[2], lambda *a: W + 0x200); d.call(CAM[3], W + 0x300, W, i, 1); return got
body = [f for f in re.findall(r'func_start (\w+)\n(.*?)func_end', open(T + '/ov01.s').read(), re.S) if 'ov01_02206478' in f[1]][0]
CAM = [re.findall(r'\tbl (\w+)', body[1])[i] for i in (2, 4)] + ['ov01_021EAC4C', body[0]]
check('camera outside / in houses: away, down, wide, flat, near', (cam(0), cam(4)), ([667, 48.7, 8.1, 0, 150], [1564, 49.9, 3.5, 1, 150]))
check('  3D view', (cam(0, 'view3d'), cam(4, 'view3d')), ([398, 42.7, 13.4, 0, 150], [404, 43.9, 13.4, 0, 150]))
check('  3D view, strong', (cam(0, 'view3dplus'), cam(4, 'view3dplus')), ([299, 39.7, 17.6, 0, 80], [303, 40.9, 17.6, 0, 80]))
check('  special cameras untouched', all(cam(i) == cam(i, 'view3d') for i in (1, 3, 5, 8, 10, 11, 13)), True)

# ---- switching while the game runs
def field(d, step): d.w(W + 0x7E, step, '<H'); d.at('sub_0205C67C', lambda *a: walked.append(1)); walked = []; \
    d.at('sub_02054918', lambda *a: 0); r = d.call('ov02_02246C8C', W); return r, len(walked)
check('wild Pokemon: just after a battle, later', (field(DS(), 2), field(DS(), 9)[1]), ((0, 0), 1))
check('  with mod', (field(DS('nowild'), 2), field(DS('nowild'), 9)), ((0, 0), (0, 0)))
image = lambda d, *ms: all(bytes(d.u.mem_read(IMG[k][0], len(IMG[k][1]))) == IMG[k][1] for k in ms)
d = DS('shiny'); d.press('L', 'R', 'up'); check('L+R+up: no wild Pokemon on', (d.on(), field(d, 9)), (['Always shiny', 'No wild Pokemon'], (0, 0)))
d.press('L', 'R', 'up'); check('  again: off', (d.on(), field(d, 9)[1]), (['Always shiny'], 1))
d.press('L', 'R', 'left'); check('  last one off: the game is as it was, to the byte', (d.on(), image(d, -1, 1, 2)), ([], True))
d = DS('shiny'); n = d.on()
for b in (['L', 'up'], ['R', 'up'], ['L', 'R'], ['L', 'R', 'up', 'A'], ['L', 'R', 'START', 'up'], ['L', 'R', 'START', 'SELECT']): d.press(*b)
d.press('L', 'R', 'SELECT', n=6); d.press('L', 'R', 'START', 'SELECT', n=60); d.press('L', 'R', 'up', n=7)
check('other buttons, too short, the reset: nothing', d.on(), n)
NAMES = dict(up='No wild Pokemon', down='Walk through walls', left='Always shiny', right='100% catch rate', A='One-hit knockout', B='Your HP never drops', X='EXP x100', Y='Items never run out')
for b, t in NAMES.items():
    d = DS('ivs'); d.press('L', 'R', b, n=40); check('  L+R+' + b, sorted(d.on()), sorted(['Perfect IVs', t]))
d = DS('exp10', 'view3d', 'money'); d.press('L', 'R', 'X'); a = d.on(); d.press('L', 'R', 'X'); check('X belongs to the EXP mod that is ticked', (a, d.on()), (['3D view', 'Money always full'], ['3D view', 'EXP x10', 'Money always full']))
d.press('L', 'R', 'SELECT'); a = d.on(); b = image(d, -1, 1, 2); d.press('L', 'R', 'SELECT'); check('L+R+SELECT: all off, all back', (a, b, d.on()), ([], True, ['3D view', 'EXP x10', 'Money always full']))
def pick(d, name, v):                  # as the page in the game's menu does it: one byte
    t = 0x03800000 + d.cheat_at() + 8; b = bytes(d.u.mem_read(t, 20 + 32 * 40)); i = next(i for i in range(b[12]) if b[20 + 32 * i:].startswith(name.encode() + b'\0')); d.u.mem_write(t + 44 + 32 * i, bytes([v]))
d = DS('none'); one = {}
for i in range(20):
    t = 0x03800000 + d.cheat_at() + 8; b = bytes(d.u.mem_read(t, 20 + 32 * 40)); nm = b[20 + 32 * i:44 + 32 * i].split(b'\0')[0].decode()
    for bt in (False, True):
        d = DS('none', battle=bt); ms = (-1, 12) if bt else (-1, 1, 2)
        if nm in ('Fast level-ups', 'Your HP never drops') and bt: continue
        pick(d, nm, 1); d.key(0x2FF); d.tick(); d.tick(); ch = not image(d, *ms); pick(d, nm, 0); [d.tick() for _ in range(3)]; one[nm] = one.get(nm, False) or ch; assert image(d, *ms), nm
check('every mod on and off again: the game is as it was', (len(one), [k for k, v in one.items() if not v]), (20, ['Your HP never drops', 'Fast level-ups']))
d = DS('none', battle=True); pick(d, 'Fast level-ups', 1); d.press('L', 'R', 'B'); a = image(d, -1, 12)
save = bytes(d.u.mem_read(*[IMG[12][0], len(IMG[12][1])])); d.u.mem_write(*IMG[1]); d.u.mem_write(*IMG[2]); d.tick(); b = image(d, -1, 1, 2); d.u.mem_write(*IMG[12]); d.tick()
check('level-ups and HP: not in the middle of a battle, but in the next', (a, b, image(d, 12)), (True, True, False))
pick(d, 'Fast level-ups', 0); pick(d, 'Your HP never drops', 0); d.tick(); a = image(d, 12); d.u.mem_write(*IMG[1]); d.u.mem_write(*IMG[2]); [d.tick() for _ in range(3)]; b = image(d, -1, 1, 2); d.u.mem_write(*IMG[12]); d.tick()
check('  the same for off', (a, b, image(d, -1, 12)), (False, True, True))
d = DS('none'); d.key(0x3FF & ~0x340); snd = []
for i in range(24): d.tick(); snd.append((d.r(0x040004D0, '<I'), 0x10000 - d.r(0x040004D8, '<H')))
check('a tone that goes up, then silence', ([x for i, x in enumerate(snd) if not i or snd[i - 1] != x]), [(0, 0x10000), (0xE3400040, 2380), (0xE3400040, 1190), (0, 1190)])
d = DS('none'); [d.w(0x04000400 + 16 * c, 0x80000000, '<I') for c in range(16)]; d.press('L', 'R', 'up'); check('  no free channel: the game keeps its sound', ([d.r(0x04000400 + 16 * c, '<I') for c in range(16)], d.on()), ([0x80000000] * 16, ['No wild Pokemon']))
cnt = [0]; d = DS(*al); h = d.u.hook_add(UC_HOOK_CODE, lambda *a: cnt.__setitem__(0, cnt[0] + 1)); d.tick(); d.u.hook_del(h); check('time the ARM7 needs per picture: less than 3%', cnt[0] < 560190 * .03 / 4, True); print('     %d instructions' % cnt[0])
print(ok, 'checks passed')
