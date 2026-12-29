# KvC Driftblade. Needs devkitARM, libctru, citro3d (devkitPro "3ds-dev") and for the .cia also makerom and bannertool.
#   make assets   pictures, music and voices into romfs/ (python3, see tools/)
#   make          driftblade.3dsx
#   make cia      driftblade.cia (FBI)
ifeq ($(strip $(DEVKITARM)),)
$(error "Please set DEVKITARM in your environment")
endif
CTRULIB ?= $(DEVKITPRO)/libctru
P       := $(DEVKITARM)/bin/arm-none-eabi-
export PATH := $(DEVKITPRO)/tools/bin:$(DEVKITARM)/bin:$(PATH)
VMAJOR := 1
VMINOR := 1
VMICRO := 0
TITLE  := KvC Driftblade
DESC   := Slice. Drift. Deliver noodles.
AUTHOR := K-Vibecoded
ARCH   := -march=armv6k -mtune=mpcore -mfloat-abi=hard -mtp=soft
CFLAGS := -O2 -g -std=gnu11 -ffast-math -mword-relocations -ffunction-sections -fdata-sections -fomit-frame-pointer $(ARCH) -Wall -Wno-misleading-indentation -Wno-parentheses -Wno-format-truncation -Wno-unused-function -D__3DS__ -Isource -Ibuild -I$(CTRULIB)/include $(EXTRA)
SRC    := $(wildcard source/*.c)
OBJ    := $(SRC:source/%.c=build/%.o) build/vshader_shbin.o build/mshader_shbin.o
ROM    := $(wildcard romfs/*)

all: driftblade.3dsx
cia: driftblade.cia
build:
	@mkdir -p build
build/%_shbin.h build/%_shbin.o: source/%.v.pica | build
	python3 tools/check_shader.py $<
	picasso -o build/$*.shbin $<
	bin2s -a 4 -H build/$*_shbin.h build/$*.shbin > build/$*_shbin.s
	$(P)gcc $(ARCH) -c build/$*_shbin.s -o build/$*_shbin.o
build/%.o: source/%.c $(wildcard source/*.h) build/vshader_shbin.h build/mshader_shbin.h | build
	$(P)gcc $(CFLAGS) -c $< -o $@
driftblade.elf: $(OBJ)
	$(P)gcc -specs=3dsx.specs $(ARCH) -g -Wl,--gc-sections $(OBJ) -L$(CTRULIB)/lib -lcitro3d -lctru -lm -o $@
driftblade.smdh: meta/icon.png
	bannertool makesmdh -s "$(TITLE)" -l "$(TITLE) - $(DESC)" -p "$(AUTHOR)" -i $< -r regionfree -f visible,nosavebackups,allow3d -o $@
driftblade.3dsx: driftblade.elf driftblade.smdh $(ROM)
	3dsxtool driftblade.elf $@ --smdh=driftblade.smdh --romfs=romfs
build/banner.bnr: meta/banner.png meta/banner.wav | build
	bannertool makebanner -i meta/banner.png -a meta/banner.wav -o $@
driftblade.cia: driftblade.elf driftblade.smdh build/banner.bnr meta/driftblade.rsf $(ROM)
	cp driftblade.elf build/strip.elf && $(P)strip build/strip.elf
	makerom -f cia -o $@ -target t -exefslogo -rsf meta/driftblade.rsf -elf build/strip.elf -icon driftblade.smdh -banner build/banner.bnr -DAPP_ROMFS=romfs -DAPP_TITLE="$(TITLE)" -DAPP_PRODUCT_CODE=CTR-P-KVDB -DAPP_UNIQUE_ID=0xF4B5D -major $(VMAJOR) -minor $(VMINOR) -micro $(VMICRO)
assets:
	python3 tools/gen_models.py
	python3 tools/gen_story.py
	python3 tools/gen_assets.py
	python3 tools/gen_audio.py
	python3 tools/gen_meta.py
clean:
	rm -rf build driftblade.elf driftblade.3dsx driftblade.smdh driftblade.cia
.PHONY: all cia assets clean
