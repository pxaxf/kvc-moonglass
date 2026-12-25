#!/bin/bash
# Builds out/KvCMoonMods.3gx in the container pablomk7/libctrpf:0.8.0
set -e
cd "$(dirname "$0")"; mkdir -p out
export PATH=$DEVKITARM/bin:$DEVKITPRO/tools/bin:$PATH
L=${CTRPFLIB:-$DEVKITPRO/libctrpf}; C=$DEVKITPRO/libctru
A="-march=armv6k -mtune=mpcore -mfloat-abi=hard -mtp=soft"
one() { # name, extra flags
arm-none-eabi-g++ $A -Os -Wall -Wextra -mword-relocations -fomit-frame-pointer -ffunction-sections -fno-strict-aliasing \
  -fno-rtti -fno-exceptions -std=gnu++17 -D__3DS__ $2 -Iinclude -isystem $L/include -isystem $C/include -c main.cpp -o out/$1.o
arm-none-eabi-g++ -T 3gx.ld $A -Os -Wl,--gc-sections,--strip-discarded,--strip-debug out/$1.o -L$L/lib -L$C/lib -lctrpf -lctru -o out/$1.elf
3gxtool -s out/$1.elf KvCMoonMods.plgInfo out/$1.3gx
}
one KvCMoonMods ""

one test-direct "-DTEST_DIRECT"
sha256sum out/*.3gx
grep -n "Event" -B3 -A22 $L/include/CTRPluginFramework/System/Process.hpp | head -150; cat $L/include/CTRPluginFramework/System/Thread*.hpp | head -80; grep -rn "threadCreate" $L/include $C/include | head -4
