#!/bin/bash
# makes moontest.cia (needs devkitARM, makerom, bannertool)
set -e
command -v awk || apt-get install -y mawk
cd "$(dirname "$0")"; G=$DEVKITARM/bin/arm-none-eabi-gcc
A="-march=armv6k -mtune=mpcore -mfloat-abi=hard -mtp=soft"
$G $A -O2 -D__3DS__ -I$DEVKITPRO/libctru/include source/main.c -specs=3dsx.specs -L$DEVKITPRO/libctru/lib -lctru -lm -o t.elf
# libctru's register stub: first instruction becomes "b instead_of_libctru"
NM=$DEVKITARM/bin/arm-none-eabi-nm; RE=$DEVKITARM/bin/arm-none-eabi-readelf
F=$((16#$($NM t.elf | awk '$3=="GSPGPU_RegisterInterruptRelayQueue"{print $1}'))); T=$((16#$($NM t.elf | awk '$3=="instead_of_libctru"{print $1}')))
read -r OFF VA < <($RE -lW t.elf | awk '$1=="LOAD"{print $2,$3; exit}')
B=$(( (((T - F - 8) >> 2) & 0xFFFFFF) | 0xEA000000 )); POS=$(( F - VA + OFF ))
printf "$(printf '\\x%02x\\x%02x\\x%02x\\x%02x' $((B&255)) $((B>>8&255)) $((B>>16&255)) $((B>>24&255)))" | dd of=t.elf bs=1 seek=$POS conv=notrunc status=none
$DEVKITARM/bin/arm-none-eabi-objdump -d t.elf | grep -A2 -E '<(GSPGPU_RegisterInterruptRelayQueue|game_register)>:'
# The emulator loads no plugins into apps that begin like homebrew ("mov r4, lr" at 0x20): write it as "add r4, lr, #0"
O=$(LC_ALL=C grep -obUaP '\x0E\x40\xA0\xE1' t.elf | head -1 | cut -d: -f1)
printf '\x00\x40\x8E\xE2' | dd of=t.elf bs=1 seek=$O conv=notrunc status=none
sed -e 's/^RomFs:/#RomFs:/; s/^  RootPath .*//; s/ReleaseKernelMinor .*/ReleaseKernelMinor : "46"/; s/SystemMode  .*/SystemMode : 80MB/' ../../meta/moonfix.rsf > t.rsf
bannertool makebanner -i ../../meta/banner.png -a ../../meta/banner.wav -o t.bnr
bannertool makesmdh -s "Moon Test" -l "Moon Test" -p KvC -i ../../meta/icon.png -r regionfree -f visible -o t.icn
makerom -f cia -o moontest.cia -target t -exefslogo -rsf t.rsf -elf t.elf -icon t.icn -banner t.bnr -DAPP_TITLE="Moon Test" -DAPP_PRODUCT_CODE=CTR-P-KVCT -DAPP_UNIQUE_ID=0x1B51 -major 2 -minor 2 -micro 0
