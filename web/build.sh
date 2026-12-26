#!/bin/sh
# Builds data/phone.bin (the page that the 3DS sends to the phone).
# Needs clang, lld, wasi-libc, python3 and git. The result is in the repository,
# so this is only needed after a change in this folder.
set -e
cd "$(dirname "$0")"
D=${DEPS:-build}; mkdir -p "$D"
get() { [ -d "$D/$1" ] || { git clone -q "https://github.com/$2" "$D/$1"; git -C "$D/$1" checkout -q "$3"; }; }
get minih264 lieff/minih264 5d2b0058143ae225a7eb9664bba1f7324ab4a098
get minimp4 lieff/minimp4 06f20cb7a5bb6efd3899eb7e1ff920782cb98392
get vo-aacenc mstorsjo/vo-aacenc a277487e051e92e99a532294eed3c673f4d879f2
A="$D/vo-aacenc"
clang --target=wasm32-wasi --sysroot=/usr -isystem /usr/include/wasm32-wasi -L/usr/lib/wasm32-wasi -O3 -fwrapv -DSPEED=2 -D__unused=  -w -mexec-model=reactor -nostartfiles \
	-ffunction-sections -fdata-sections -I"$D/minih264" -I"$D/minimp4" -I"$A/aacenc/inc" -I"$A/aacenc/basic_op" -I"$A/common/include" \
	mp4.c mux.c ../source/jpegdec.c ../source/jpeg.c ../source/stamp.c ../source/seal.c "$A"/aacenc/src/*.c "$A"/aacenc/basic_op/*.c "$A"/common/cmnMemory.c \
	-Wl,--gc-sections,--no-entry,--strip-all,-z,stack-size=524288 -o "$D/mp4.wasm"
python3 - "$D/mp4.wasm" <<'P'
import base64, gzip, sys
page = open('phone.html').read().replace('@WASM@', base64.b64encode(open(sys.argv[1], 'rb').read()).decode())
open('../data/phone.bin', 'wb').write(gzip.compress(page.encode(), 9, mtime=0))
print('phone.bin', len(open('../data/phone.bin', 'rb').read()), 'bytes')
P
