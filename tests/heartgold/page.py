"""The real "Mods" page of the built nds-bootstrap in an ARM emulator, with a stand-in for the second processor's side.
page.py <cardenginei_arm9_igm.elf + .bin folder> <c.bin: the cheat list> <nds-bootstrap source> <pictures folder>"""
import struct, sys, subprocess
from elftools.elf.elffile import ELFFile
from unicorn import *
from unicorn.arm_const import *
from PIL import Image
D, LIST, SRC, OUT = sys.argv[1:]
E = ELFFile(open(D + '/cardenginei_arm9_igm.elf', 'rb')); Y = {y.name: y['st_value'] for y in E.get_section_by_name('.symtab').iter_symbols()}
IGM = 0x02F88000; SH = 0x02FFF750; END = 0x02E00000
def lz(b):                                      # Nintendo LZ77
    n = struct.unpack('<I', b[:4])[0] >> 8; o = bytearray(); i = 4
    while len(o) < n:
        f = b[i]; i += 1
        for k in range(8):
            if len(o) >= n: break
            if f << k & 0x80:
                v = b[i] << 8 | b[i + 1]; i += 2
                for _ in range((v >> 12) + 3): o.append(o[-(v & 0xFFF) - 1])
            else: o.append(b[i]); i += 1
    return bytes(o)
font = lz(open(SRC + '/retail/nitrofiles/fonts/ascii.lz77', 'rb').read())
KEY = dict(A=1, B=2, SELECT=4, up=64, down=128, Y=2048, L=512)
class Page:
    def __init__(s, lst, at=0x037DC000):
        u = s.u = Uc(UC_ARCH_ARM, UC_MODE_ARM); u.ctl_set_cpu_model(UC_CPU_ARM_946)
        for a, n in ((0x02000000, 0x1000000), (0x04000000, 0x10000), (0x05000000, 0x1000), (0x06000000, 0x1000000), (0x03000000, 0x1000000)): u.mem_map(a, n)
        u.mem_write(IGM, open(D + '/cardenginei_arm9_igm.bin', 'rb').read()); u.mem_write(IGM, b'\0' * 0xA0C)
        t = bytearray(0xA0C); put = lambda o, x: t.__setitem__(slice(o, o + len(x)), x)
        put(0, b'v2.9.1'); put(20, b'nds-bootstrap')
        for i, m in enumerate(('Return to Game', 'Reset Game', 'Screenshot...', 'Manual...', 'Dump RAM', 'Options...', 'RAM Viewer...', 'Quit Game')): put(108 + 20 * i, m.encode())
        put(108 + 160 + 240, font[:0x800]); put(108 + 160 + 240 + 2048, struct.pack('<BxHBxxxii', 0, KEY['L'] | KEY['down'] | KEY['SELECT'], 0, 0, 0))
        u.mem_write(IGM, bytes(t)); u.mem_write(Y['sharedAddr'], struct.pack('<I', SH))
        u.mem_write(SH - 0x74C, bytes(range(0xC0))); u.mem_write(SH + 16, struct.pack('<I', 0x554E454D)); u.mem_write(SH + 24, struct.pack('<III', 0xF, 0x1000000C, 34))
        for f in ('changeMpu', 'revertMpu'): u.mem_write(Y[f] + 4, struct.pack('<I', 0xE12FFF1E))
        s.at = at + 0x3E8; u.mem_write(s.at, lst); s.line = 0; s.keys = []; s.calls = []; s.shots = {}; s.frame = 0
        u.hook_add(UC_HOOK_MEM_READ, s.vcount, begin=0x04000006, end=0x04000007); u.hook_add(UC_HOOK_INTR, lambda *a: None)
        u.hook_add(UC_HOOK_CODE, lambda *a: s.r(SH + 16) == 0x54495845 and s.arm7(), begin=Y['swiDelay'] & ~1, end=Y['swiDelay'] & ~1)      # leaving: it only waits
        u.hook_add(UC_HOOK_MEM_INVALID, lambda u, k, a, *r: print('invalid access %08x' % a))
    def r(s, a): return struct.unpack('<I', bytes(s.u.mem_read(a, 4)))[0]
    def w(s, a, v): s.u.mem_write(a, struct.pack('<I', v & 0xFFFFFFFF))
    def vcount(s, u, k, a, n, v, d):
        s.line = 191 if s.line != 191 else 0; u.mem_write(0x04000006, struct.pack('<H', s.line))
        if s.line: s.arm7()
    def arm7(s):                                # as in cardenginei/arm7/source/inGameMenu.c
        s.frame += 1; c = s.r(SH + 16); a, b, o = (s.r(SH + 4 * i) for i in range(3))
        if s.keys:
            k = s.keys[0]; s.u.mem_write(SH + 20, struct.pack('<I', k[0])); k[1] -= 1
            if k[1] == 0:
                if k[2]: s.shots[k[2]] = s.text()
                s.keys.pop(0)
        if c == 0x524D4152: s.u.mem_write(a, bytes(s.u.mem_read(b, 0xC0)))
        elif c == 0x574D4152: s.u.mem_write(b + o, bytes(s.u.mem_read(a + o, 1))); s.calls.append((b + o - s.at, bytes(s.u.mem_read(b + o, 1))[0]))
        elif c == 0x54495845: s.w(SH + 16, 0); s.done = True; return
        elif c != 0x554E454D: raise SystemExit('unknown command %08x' % c)
        s.w(SH + 16, 0x554E454D)
        if not s.keys: s.u.emu_stop()
    def text(s):
        s.map = [struct.unpack('<H', bytes(s.u.mem_read(0x06200000 + 0x7800 + 2 * i, 2)))[0] for i in range(768)]
        return [''.join(chr(v & 255) if 32 <= v & 255 < 127 else ' ' for v in s.map[y * 32:y * 32 + 32]) for y in range(24)]
    def run(s, *k):                             # each: buttons pressed for 3 pictures, then let go; name = keep what is on the screen
        s.keys = [[KEY['L'] | KEY['down'] | KEY['SELECT'], 5, ''], [0, 5, '']]
        for x in k: b, _, nm = x.partition(':'); s.keys += [[KEY[b], 3, ''], [0, 12, nm]]
        s.done = False; u = s.u; u.reg_write(UC_ARM_REG_CPSR, 0x1F); u.reg_write(UC_ARM_REG_SP, 0x02F91A00); u.reg_write(UC_ARM_REG_LR, END)
        s.w(0x02D00000, 2); u.reg_write(UC_ARM_REG_R0, 0x02D00000); u.reg_write(UC_ARM_REG_R1, 2); u.reg_write(UC_ARM_REG_R2, 0)
        before = bytes(u.mem_read(0x06200000, 0x8000)), bytes(u.mem_read(0x05000000, 0x1000))
        u.emu_start(Y['inGameMenu'] | 1 if Y['inGameMenu'] & 1 else Y['inGameMenu'], END, count=80000000)
        s.same = before == (bytes(u.mem_read(0x06200000, 0x8000)), bytes(u.mem_read(0x05000000, 0x1000)))
        assert bytes(u.mem_read(SH - 0x74C, 0xC0)) == bytes(range(0xC0)) or s.keys == [] and not s.done, 'borrowed memory'
        return s
def picture(lines, cmap, name):
    pal = [(255,) * 3, (180,) * 3, (150,) * 3, (170, 215, 255), (222, 0, 0), (0, 222, 0)] + [(255,) * 3] * 10
    im = Image.new('RGB', (256, 192))
    for i, v in enumerate(cmap):
        c, p = v & 255, v >> 12
        for y in range(8):
            for x in range(8):
                if font[c * 8 + y] >> x & 1: im.putpixel((i % 32 * 8 + x, i // 32 * 8 + y), pal[p])
    im.resize((768, 576), 0).save('%s/%s.png' % (OUT, name))
lst = open(LIST, 'rb').read(); t = 8
want = lambda p: [bytes(p.u.mem_read(p.at + t + 20 + 32 * i, 24)).split(b'\0')[0].decode() for i in range(lst[t + 12]) if bytes(p.u.mem_read(p.at + t + 20 + 32 * i + 24, 1)) != b'\0']
n = 0
def check(what, got, w):
    global n; assert got == w, '%s: got %r, expected %r' % (what, got, w); n += 1; print('  %-50s %s' % (what, got))
for at in (0x037DC000, 0x0301C000):
    p = Page(lst, at); first = want(p); p.run('down:main'); picture(p.shots['main'], p.map, 'page-main'); check('second line of the menu', p.shots['main'][1].strip(' >')[:7], 'Mods...')
    p = Page(lst, at).run('down', 'A:mods'); picture(p.shots['mods'], p.map, 'page-mods'); print('\n'.join('     |' + l + '|' for l in p.shots['mods']))
    shown = [l[2:25].strip() for l in p.shots['mods'][1:21] if l[28:].strip() == 'on']; check('ticked ones are shown as on', shown, first)
    p = Page(lst, at).run('down', 'A', *['down'] * 18, 'down:end', 'down:round', 'up:back', 'A:off'); picture(p.shots['end'], p.map, 'page-end')
    check('last one', [l for l in p.shots['end'] if l[0] == '>'][0][2:].split('  ')[0], 'Walk through walls'); check('  after it the first', [l for l in p.shots['round'] if l[0] == '>'][0][2:9], '3D view')
    check('  A switches it', (want(p), len(p.calls)), (first + ['Walk through walls'], 1))
    p = Page(lst, at).run('down', 'A', 'down', 'A:both'); check('strong 3D view switches the other one off', (want(p), p.calls), (['3D view, strong'] + first[1:], [(t + 20 + 32 + 24, 1), (t + 20 + 24, 0)]))
    p = Page(lst, at).run('down', 'A', 'Y:none'); check('Y: all off', want(p), []); check('  only these bytes changed', len(p.calls), len(first))
    p = Page(lst, at).run('down', 'A', 'A', 'B:again', 'B'); check('back to the menu, back to the game', (p.shots['again'][0].strip(' >'), p.done, p.same), ('Return to Game', True, True))
long = bytearray(lst[:t + 20 + 32 * 20]) + b''.join((b'Extra %d' % i).ljust(24, b'\0') + bytes(8) for i in range(19)) + bytes(0x400); long[t + 12] = 39
p = Page(bytes(long)).run('down', 'A', *['down'] * 24, 'A:mid', 'up', 'up', *['down'] * 15, 'down:end', 'A'); picture(p.shots['mid'], p.map, 'page-long'); check('39 mods: the list moves along', ([l[2:10].strip() for l in p.shots['mid'] if l[0] == '>'], [l[2:10] for l in p.shots['end'] if l[0] == '>']), (['Extra 4'], ['Extra 18']))
p = Page(b'\0' * 0x400).run('down', 'A:empty', 'A', 'Y', 'up', 'B:again', 'B'); check('no mods in this game', (p.shots['empty'][3].strip(), p.shots['again'][0].strip(' >'), p.calls, p.done, p.same), ('No mods from KvC Moonfix here.', 'Return to Game', [], True, True))
print(n, 'checks passed')
