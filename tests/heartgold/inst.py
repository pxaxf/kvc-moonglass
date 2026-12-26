"""Putting the Mods page on the SD card and taking it away again. inst.py <build> <hg_tool> <TWiLight's ini reader>"""
import os, shutil, subprocess, sys
T, TOOL, INI = sys.argv[1:]; C = '/tmp/hginst'; N = C + '/_nds/'; NAME = 'Pokémon HeartGold (USA) [x].nds'
new = open('dsmenu/bootstrap/nds-bootstrap-nightly.nds', 'rb').read()
def card(twl=True, icons=False):
    shutil.rmtree(C, ignore_errors=True); os.makedirs(C + '/roms'); shutil.copy(T + '/us.nds', C + '/roms/' + NAME); os.makedirs(N)
    if twl: os.makedirs(N + 'TWiLightMenu')
    if icons: os.makedirs(N + 'ntr-forwarder'); put('ntr-forwarder/sdcard.nds', b'x')
def put(p, b): os.makedirs(os.path.dirname(N + p), exist_ok=True); open(N + p, 'wb').write(b)
get = lambda p: open(N + p, 'rb').read() if os.path.exists(N + p) else None
tool = lambda *a: subprocess.check_output([TOOL, C, 'shiny', *a]).decode().splitlines()[-1]
val = lambda p, k='BOOTSTRAP_FILE': int(subprocess.check_output([INI, N + p, 'GAMESETTINGS', k]))
B = 'nds-bootstrap-nightly.nds'; K = 'nds-bootstrap-nightly_before_moonfix.nds'; I = 'TWiLightMenu/gamesettings/%s.ini' % NAME; F = 'ntr-forwarder/gamesettings/%s.ini' % NAME
n = 0
def ok(what, x):
    global n; assert x, what; n += 1; print('  ' + what)
card(); ok('fresh card: on', tool('+') == 'page: set 1, on 1' and get(B) == new and val(I) == 1 and get(F) is None)
ok('twice: nothing new', tool('+') == 'page: set 1, on 1' and get(K) is None and get(I).count(b'BOOTSTRAP') == 1)
ok('off: file gone, setting back to default', tool('-') == 'page: set 1, on 0' and get(B) is None and val(I) == -1 and os.listdir(N) == ['TWiLightMenu'])
ok('off again', tool('-') == 'page: set 1, on 0')
card(icons=True); put(I, b'[GAMESETTINGS]\r\nDIRECT_BOOT = 0\r\nBOOTSTRAP_FILE = -1\r\nCHEATS = 1\r\n'); put(F, b'[GAMESETTINGS]\nLANGUAGE = 2'); put(B, b'their own nightly'); put('nds-bootstrap-release.nds', b'release')
ok('both frontends, other settings stay', tool('+') == 'page: set 1, on 1' and [val(I), val(I, 'CHEATS'), val(I, 'DIRECT_BOOT'), val(F), val(F, 'LANGUAGE')] == [1, 1, 0, 1, 2])
ok('their own nightly is kept, the release is not touched', get(K) == b'their own nightly' and get('nds-bootstrap-release.nds') == b'release')
ok('  and comes back', tool('-') == 'page: set 1, on 0' and get(B) == b'their own nightly' and get(K) is None and val(F) == -1 and val(I, 'CHEATS') == 1)
import hashlib
card(); put(B, b'an older one of ours'); put('nds-bootstrap-nightly.moonfix.txt', hashlib.sha256(b'an older one of ours').hexdigest().encode() + b'\ntext\n')
ok('an earlier version of ours is replaced, not kept', tool('+') == 'page: set 1, on 1' and get(K) is None and get(B) == new)
put(B, b'updated by the user'); ok('replaced by somebody else: seen, and set aside', tool() != '' and tool('-') == 'page: set 1, on 0' and get(B) == b'updated by the user' and tool('+') == 'page: set 1, on 1' and get(K) == b'updated by the user')
card(twl=False, icons=True); ok('icons only', tool('+') == 'page: set 1, on 1' and val(F) == 1 and not os.path.exists(N + 'TWiLightMenu'))
card(); put(I, b'BOOTSTRAP_FILES = 3\n[OTHER]\nX = 1\n'); ok('strange settings file', tool('+') == 'page: set 1, on 1' and val(I) == 1)
print(n, 'checks passed')
