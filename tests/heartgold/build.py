"""Puts the assembled pieces of the US version at their real addresses and packs them into a stand-in for the game:
real code where the mods work, nothing else. No game can be played with it. Also writes sym.json for run.py."""
import json, re, struct, subprocess, sys, os
from elftools.elf.elffile import ELFFile
import ndspy.codeCompression as cc
O, OUT = sys.argv[1], sys.argv[2]
def first(src): return int(re.search(r'func_start \w+\n\w+: ; 0x0*([0-9A-F]+)', open(src).read()).group(1), 16)
A = O + '/../asm/'
MODS = {-1: [('render_text', A + 'render_text.s'), ('player_data', A + 'player_data.s'), ('unk_0205C268', A + 'unk_0205C268.s'), ('unk_0206979C', A + 'unk_0206979C.s'), ('pokemon_full', O + '/../pokemon_full.s'), ('bag_full', O + '/../bag_full.s')],
        1: [('overlay_01', A + 'overlay_01.s')], 2: [('overlay_02', A + 'overlay_02.s')], 12: [('overlay_12', A + 'overlay_12.s')]}
sh = lambda *c: subprocess.check_call(c)
sym, img, stubs = {}, {}, {}
os.makedirs(OUT, exist_ok=True)
undefined, have = set(), set()
for m, l in MODS.items():
    for f, s in l:
        for y in ELFFile(open('%s/%s.o' % (O, f), 'rb')).get_section_by_name('.symtab').iter_symbols():
            if y['st_shndx'] == 'SHN_UNDEF' and y.name: undefined.add(y.name)
            elif y.name and y['st_info']['bind'] == 'STB_GLOBAL': have.add(y.name)
names = sorted(undefined)
const = [n for n in names if re.fullmatch('[A-Z][A-Z0-9_]+', n)]; names = [n for n in names if n not in const]
open(OUT + '/stub.s', 'w').write('.syntax divided\n.text\n' + ''.join('.weak %s\n.set %s, 1\n' % (n, n) for n in const) + ''.join(('.weak %s\n.balign 4\n%s: .space 256\n' if re.match('g[A-Z]|_0', n) else '.weak %s\n.thumb_func\n%s: bx lr\nnop\n') % (n, n) for n in names))
sh('arm-none-eabi-as', '-mcpu=arm946e-s', OUT + '/stub.s', '-o', OUT + '/stub.o')
for m, l in MODS.items():
    parts = []
    for f, s in l:
        base = first(s)
        ld = 'SECTIONS { . = 0x%X; .text : { *%s.o(.text) } .rest : { *%s.o(.rodata) *%s.o(.data) *%s.o(.sinit) *%s.o(.bss) } .stub 0x02390000 : { *stub.o(.text) } }' % ((base,) + (f,) * 5)
        open(OUT + '/l.ld', 'w').write(ld)
        e = '%s/%s.elf' % (OUT, f)
        sh('arm-none-eabi-ld', '-T', OUT + '/l.ld', '%s/%s.o' % (O, f), OUT + '/stub.o', '-o', e)
        E = ELFFile(open(e, 'rb'))
        for sec in ('.text', '.rest'):
            x = E.get_section_by_name(sec)
            if x and x['sh_size'] and (sec == '.text' or m >= 0): parts.append((x['sh_addr'], x.data() if x['sh_type'] != 'SHT_NOBITS' else b'\0' * x['sh_size']))
        for y in E.get_section_by_name('.symtab').iter_symbols():
            if y.name and y['st_value'] >> 16 >= 0x239: stubs[y.name] = y['st_value'] & ~1
            elif y.name: sym[y.name] = y['st_value'] & ~1 if y['st_info']['type'] == 'STT_FUNC' else y['st_value']
    lo = 0x02000000 if m < 0 else parts[0][0]
    hi = max(a + len(d) for a, d in parts)
    b = bytearray((hi - lo + 31) & ~31)
    for a, d in sorted(parts, key=lambda q: -len(q[1])):
        assert not any(b[a - lo:a - lo + len(d)]) or m >= 0, hex(a)
        b[a - lo:a - lo + len(d)] = d
    img[m] = (lo, b)
json.dump({'sym': sym, 'stubs': stubs, 'img': {str(m): lo for m, (lo, b) in img.items()}}, open(OUT + '/sym.json', 'w'))
for m, (lo, b) in img.items(): open('%s/m%d.bin' % (OUT, m), 'wb').write(b)

def rom(path, code, pack=True, shift=0, title=b'POKEMON HG'):
    a9 = bytearray(img[-1][1])
    if shift:                                     # another language: everything lies a little further back
        a9 = bytearray(a9[:0x1000]) + bytearray(shift) + a9[0x1000:]
    struct.pack_into('<8I', a9, 0xB60, 0, 0, 0, 0, 0, 0, 0xDEC00621, 0x2106C0DE)
    if pack:
        c = bytearray(cc.compress(bytes(a9), True))
        struct.pack_into('<I', c, 0xB60 + 20 - 4 + 0, 0)
        struct.pack_into('<I', c, 0xB60 + 16, 0x02000000 + len(c))
        a9 = c
    a9 += struct.pack('<3I', 0xDEC00621, 0xB60, 0)
    h = bytearray(0x4000)
    h[0:len(title)] = title; h[12:16] = code; h[16:18] = b'01'
    body = bytearray(h); at9 = len(body); body += a9; body += b'\xff' * (-len(body) % 512)
    y9 = b''; fat = b''; files = []
    for i in range(13):
        if i in img:
            lo, d = img[i]; d = bytes(d[:0x200]) + bytes(shift) + bytes(d[0x200:]) if shift else bytes(d)
            p = bytes(cc.compress(d)) if pack else d
            y9 += struct.pack('<8I', i, lo, len(d), 0, 0, 0, len(files), (len(p) | 1 << 24) if pack else 0)
        else:
            p = b'none'; y9 += struct.pack('<8I', i, 0x021E0000, 4, 0, 0, 0, len(files), 0)
        files.append(p)
    ay = len(body); body += y9; body += b'\xff' * (-len(body) % 512)
    for p in files:
        fat += struct.pack('<2I', len(body), len(body) + len(p)); body += p; body += b'\xff' * (-len(body) % 512)
    af = len(body); body += fat
    struct.pack_into('<4I', body, 0x20, at9, 0x02000800, 0x02000000, len(a9) - 12)
    struct.pack_into('<6I', body, 0x40, 0, 0, af, len(fat), ay, len(y9))
    open(path, 'wb').write(body)
rom(OUT + '/us.nds', b'IPKE'); rom(OUT + '/de.nds', b'IPKD', shift=0x124, title=b'POKEMON HG DE'); rom(OUT + '/plain.nds', b'IPKF', pack=False)
rom(OUT + '/soul.nds', b'IPGE')
