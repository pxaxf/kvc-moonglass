#!/bin/bash
# menu7.c -> menu7.bin.h (needs arm-none-eabi-gcc and python3)
set -e; cd "$(dirname "$0")"; T=$(mktemp -d)
F="-mcpu=arm7tdmi -mthumb -mthumb-interwork -Os -ffreestanding -fno-jump-tables -fno-tree-loop-distribute-patterns -Wall -Wextra"
arm-none-eabi-gcc $F -c menu7.c -o $T/m.o; arm-none-eabi-gcc -mcpu=arm7tdmi -c start.s -o $T/s.o
arm-none-eabi-ld -Ttext=0 --entry=start $T/s.o $T/m.o -o $T/m.elf $(arm-none-eabi-gcc $F -print-libgcc-file-name)
if arm-none-eabi-objdump -h $T/m.elf | grep -E " \.(data|bss|rodata)[^ ]* +0*[1-9a-f]"; then echo "data outside the program"; exit 1; fi
arm-none-eabi-objcopy -O binary -j .text $T/m.elf $T/m.bin; cp $T/m.elf /tmp/menu7.elf
python3 - $T/m.bin > menu7.bin.h <<'P'
import sys
b = open(sys.argv[1], 'rb').read(); b += b'\0' * (-len(b) % 4); m = (0x53ED1234).to_bytes(4, 'little')
assert b.count(m) == 1
print('// Made by build.sh from menu7.c. Do not edit.\n#define MENU7_DISTANCE %d\nstatic const uint8_t MENU7[%d] = {%s};' % (b.index(m), len(b), ','.join(map(str, b))))
P
echo "$(stat -c %s $T/m.bin) bytes"
