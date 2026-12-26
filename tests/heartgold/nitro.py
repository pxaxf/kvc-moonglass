"""Lists what differs between two .nds files: programs and files inside. nitro.py <a> <b>"""
import struct, sys
def parts(p):
    b = open(p, 'rb').read(); g = lambda o: struct.unpack_from('<I', b, o)[0]
    d = {'arm9': b[g(0x20):g(0x20) + g(0x2C)], 'arm7': b[g(0x30):g(0x30) + g(0x3C)], 'arm9i': b[g(0x1C0):g(0x1C0) + g(0x1CC)], 'arm7i': b[g(0x1D0):g(0x1D0) + g(0x1DC)], 'head': b[:0x20] + b[0x68:0x6C], 'banner': b[g(0x68):g(0x68) + 0x840]}
    fnt, fat = g(0x40), g(0x48)
    def walk(i, path):
        o, first, _ = struct.unpack_from('<IHH', b, fnt + 8 * (i & 0xFFF)); o += fnt
        while b[o]:
            n = b[o] & 127; name = b[o + 1:o + 1 + n].decode('latin1'); o += 1 + n
            if b[o - 1 - n] & 128: walk(struct.unpack_from('<H', b, o)[0], path + name + '/'); o += 2
            else: s, e = struct.unpack_from('<II', b, fat + 8 * first); d[path + name] = b[s:e]; first += 1
    walk(0xF000, '/'); return d
a, b = parts(sys.argv[1]), parts(sys.argv[2])
print(len(a), 'parts;', 'different:', {k: (len(a.get(k, b'')), len(b.get(k, b''))) for k in sorted(set(a) | set(b)) if a.get(k) != b.get(k)})
