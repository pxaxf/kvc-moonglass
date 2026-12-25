#!/bin/bash
# Builds out/KvCMoonMods.3gx in the container pablomk7/libctrpf:0.8.0
set -e
cd "$(dirname "$0")"; mkdir -p out
export PATH=$DEVKITARM/bin:$DEVKITPRO/tools/bin:$PATH
L=${CTRPFLIB:-$DEVKITPRO/libctrpf}; C=$DEVKITPRO/libctru
A="-march=armv6k -mtune=mpcore -mfloat-abi=hard -mtp=soft"
arm-none-eabi-g++ $A -Os -Wall -Wextra -mword-relocations -fomit-frame-pointer -ffunction-sections -fno-strict-aliasing \
  -fno-rtti -fno-exceptions -std=gnu++17 -D__3DS__ -Iinclude -I$L/include -I$C/include -c main.cpp -o out/main.o
arm-none-eabi-g++ -T 3gx.ld $A -Os -Wl,--gc-sections,--strip-discarded,--strip-debug out/main.o -L$L/lib -L$C/lib -lctrpf -lctru -o out/KvCMoonMods.elf
3gxtool -s out/KvCMoonMods.elf KvCMoonMods.plgInfo out/KvCMoonMods.3gx
sha256sum out/KvCMoonMods.3gx
