# The outside module -> ../romfs/outside.cxi, carried and installed by the app.
#   make            the real module
#   make TEST=1     the same code as an ordinary app with made-up screens (for emulators)
.SUFFIXES:
ifeq ($(strip $(DEVKITARM)),)
$(error "Please set DEVKITARM in your environment")
endif
include $(DEVKITARM)/3ds_rules

TARGET   := $(if $(TEST),outside-test,outside)
BUILD    := build$(if $(TEST),-test)
ARCH     := -march=armv6k -mtune=mpcore -mfloat-abi=hard -mtp=soft
CFLAGS   := -g -Wall -Wextra -O2 -std=gnu11 -mword-relocations -ffunction-sections -fdata-sections \
            -fno-strict-aliasing $(ARCH) -D__3DS__ -DMOONGLASS_MODULE $(if $(TEST),-DMOONGLASS_TEST)
ASFLAGS  := -g $(ARCH)
LDFLAGS   = -specs=3dsx.specs -g $(ARCH) -Wl,-Map,$(notdir $*.map)
LIBS     := -lctru -lm

SHARED   := jpeg.c view.c avi.c level.c recorder.c camera.c adpcm.c dcim.c stamp.c
OWN      := main.c screens.c csvc.s $(if $(TEST),test_hw.c,hw.c mic_hw.c jackmic.c)

ifneq ($(notdir $(CURDIR)),$(BUILD))
export TOPDIR := $(CURDIR)
export OUTPUT := $(CURDIR)/$(TARGET)
export VPATH  := $(CURDIR)/source:$(CURDIR)/../source
export DEPSDIR := $(CURDIR)/$(BUILD)
export LD := $(CC)
.PHONY: all clean
all:
	@mkdir -p $(BUILD) ../romfs
	@$(MAKE) --no-print-directory -C $(BUILD) -f $(CURDIR)/Makefile
	@$(if $(TEST),true,makerom -f ncch -rsf moonglass.rsf -o ../romfs/outside.cxi -elf outside.elf && echo built ... outside.cxi)
clean:
	@rm -rf build build-test *.elf *.3dsx *.smdh ../romfs/outside.cxi
else
OFILES := $(patsubst %.c,%.o,$(patsubst %.s,%.o,$(SHARED) $(OWN)))
CFLAGS += -I$(TOPDIR)/source -I$(TOPDIR)/../source -I$(CTRULIB)/include
LIBPATHS := -L$(CTRULIB)/lib
jpeg.o view.o screens.o: CFLAGS += -O3
$(if $(TEST),$(OUTPUT).3dsx,$(OUTPUT).elf): 
$(OUTPUT).3dsx: $(OUTPUT).elf
$(OUTPUT).elf: $(OFILES)
-include $(DEPSDIR)/*.d
endif
