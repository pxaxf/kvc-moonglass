"""usrcheat.dat with other games and own cheats in it: everything of others must survive. db.py <build> <hg_tool> <twlparse>"""
import os, random, shutil, struct, subprocess, sys, zlib
T, TOOL, TWL = sys.argv[1:]; random.seed(4)
C = '/tmp/hgdb'; X = C + '/_nds/TWiLightMenu/extras/'; shutil.rmtree(C, ignore_errors=True); os.makedirs(X); os.makedirs(C + '/roms')
for f in ('us', 'de'): shutil.copy('%s/%s.nds' % (T, f), C + '/roms/')
pad = lambda b: b + b'\0' * (-len(b) % 4)
def cheat(n, on, words): d = pad(n.encode() + b'\0note\0') + struct.pack('<%dI' % (len(words) + 1), len(words), *words); return struct.pack('<I', len(d) // 4 | on << 24) + d
def folder(n, l, one=0): return struct.pack('<I', 0x10000000 | one << 24 | len(l)) + pad(n.encode() + b'\0\0') + b''.join(l)
def block(t, cnt, body): return pad(t.encode() + b'\0') + struct.pack('<9I', 0xF0000000 | cnt, *range(8)) + body
key = lambda p: (open(p, 'rb').read(512)[12:16], zlib.crc32(open(p, 'rb').read(512)) ^ 0xFFFFFFFF)
us = key(C + '/roms/us.nds'); games = []
for i in range(300): games.append((b'A%03d' % i, random.getrandbits(32), block('Game %d' % i, 1, cheat('c', 0, [random.getrandbits(32) for _ in range(2 * random.randint(1, 60))]))))
hg = block('My HeartGold', 5, cheat('Own one', 1, [1, 2]) + folder('Codes', [cheat('A', 0, [3, 4]), cheat('B', 1, [5, 6])], 1) + cheat('Last', 0, [7, 8]))
games.insert(150, us + (hg,))
def db(games):
    at = 0x100 + 16 * (len(games) + 1); ix = b''; d = b''
    for c, k, b in games: ix += c + struct.pack('<IQ', k, at + len(d)); d += b
    return b'R4 CheatCode\0\1'.ljust(0x100, b'\0') + ix + b'\0' * 16 + d
def read(p):
    b = open(p, 'rb').read(); l = []; i = 0x100
    while struct.unpack_from('<I', b, i + 8)[0]: l.append((b[i:i + 4],) + struct.unpack_from('<II', b, i + 4)); i += 16
    return {(c, k): b[a:l[n + 1][2] if n + 1 < len(l) else len(b)] for n, (c, k, a) in enumerate(l)}
P = X + 'usrcheat.dat'; orig = db(games); open(P, 'wb').write(orig)
tool = lambda *m: subprocess.check_output([TOOL, C, *m]).decode().splitlines()[-1]
twl = lambda r: subprocess.check_output(['setarch', '-R', TWL, P, C + '/roms/%s.nds' % r, '/tmp/x.bin']).decode().splitlines()
def on():                              # the mods that are ticked in the code TWiLight Menu++ hands over
    b = open('/tmp/x.bin', 'rb').read(); i = b.index(b'KvCMods1') - 4; assert b[i - 8:i - 4] == b'\0\0\0\xC2'
    return [b[i + 20 + 32 * k:i + 44 + 32 * k].split(b'\0')[0].decode() for k in range(b[i + 12]) if b[i + 44 + 32 * k]]
assert tool('shiny', 'money') == 'foreign on 2, save 0'
one = open(P, 'rb').read(); now = read(P)
assert all(now[c, k].startswith(b) and not now[c, k][len(b):].strip(b'\0') for c, k, b in games if (c, k) != us) and len(now) == 302
l = twl('us'); assert l[0] == '> KvC Moonfix' and [x for x in l if '[x]' in x] == ['  [x] Mod menu', '[x] Own one', '  [x] B'] and on() == ['Always shiny', 'Money always full'] and l[-1] == '[ ] Last', l
assert [x for x in twl('de') if '[x]' in x] == ['  [x] Mod menu'] and on() == ['Always shiny', 'Money always full']
assert open(X + 'usrcheat_before_moonfix.dat', 'rb').read() == orig
assert tool('shiny', 'money') == 'foreign on 2, save 0' and len(open(P, 'rb').read()) == len(one)      # does not grow
assert tool() == 'foreign on 2, save 0' and sum('[x]' in x for x in twl('us')) == 3 and on() == [] and open(X + 'usrcheat_before_moonfix.dat', 'rb').read() == orig
# icons on the HOME Menu: their own file is filled as well, or alone if there is no TWiLight Menu++
F = C + '/_nds/ntr-forwarder/'; os.makedirs(F); open(F + 'sdcard.nds', 'w').write('x'); open(P, 'wb').write(orig)
tool('shiny'); assert not os.path.exists(F + 'usrcheat.dat') and sum('[x]' in x for x in twl('us')) == 3
open(F + 'usrcheat.dat', 'wb').write(db(games[:20])); assert tool('shiny', 'quick') == 'foreign on 2, save 0'
own = lambda: subprocess.check_output(['setarch', '-R', TWL, F + 'usrcheat.dat', C + '/roms/us.nds', '/tmp/x.bin']).decode().splitlines()
assert [x for x in own() if '[x]' in x] == ['  [x] Mod menu'] and on() == ['Always shiny', 'Fast level-ups'] and sum('[x]' in x for x in twl('us')) == 3 and len(read(F + 'usrcheat.dat')) == 22
os.remove(F + 'usrcheat.dat'); os.rename(C + '/_nds/TWiLightMenu', C + '/away'); assert tool('money') == 'foreign on 0, save 0' and sum('[x]' in x for x in own()) == 1 and not os.path.exists(C + '/_nds/TWiLightMenu')
shutil.rmtree(F); assert tool('money').endswith('save 1'); os.rename(C + '/away', C + '/_nds/TWiLightMenu')
for bad in (orig[:300], b'garbage' * 99, orig[:0x108] + struct.pack('<I', 9) + orig[0x10C:]):            # damaged: left alone
    open(P, 'wb').write(bad); assert tool('shiny').endswith('save 3') and open(P, 'rb').read() == bad
print('database: others survive, no growth, damaged files are left alone')
