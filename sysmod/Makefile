# The background module -> ../romfs/module.cxi, carried and installed by the app.
#   make            the real module
#   make TEST=1     the same code as an ordinary app with made-up screens (for emulators)
.SUFFIXES:
ifeq ($(strip $(DEVKITARM)),)
$(error "Please set DEVKITARM in your environment")
endif
include $(DEVKITARM)/3ds_rules

TARGET   := $(if $(TEST),module-test,module)
BUILD    := build$(if $(TEST),-test)
ARCH     := -march=armv6k -mtune=mpcore -mfloat-abi=hard -mtp=soft
CFLAGS   := -g -Wall -Wextra -O2 -std=gnu11 -mword-relocations -ffunction-sections -fdata-sections \
            -fno-strict-aliasing $(ARCH) -D__3DS__ -DCAST_MODULE $(if $(TEST),-DCAST_TEST)
ASFLAGS  := -g $(ARCH)
LDFLAGS   = -specs=3dsx.specs -g $(ARCH) -Wl,-Map,$(notdir $*.map)
LIBS     := -lctru -lm

SHARED   := strip_enc.c
OWN      := main.c net.c cast.c sound.c csvc.s $(if $(TEST),test_hw.c,hw.c)

ifneq ($(notdir $(CURDIR)),$(BUILD))
export TOPDIR := $(CURDIR)
export OUTPUT := $(CURDIR)/$(TARGET)
export VPATH  := $(CURDIR)/source:$(CURDIR)/../common
export DEPSDIR := $(CURDIR)/$(BUILD)
export LD := $(CC)
.PHONY: all clean
all:
	@mkdir -p $(BUILD) ../romfs
	@$(MAKE) --no-print-directory -C $(BUILD) -f $(CURDIR)/Makefile
	@$(if $(TEST),true,makerom -f ncch -rsf mooncast.rsf -o ../romfs/module.cxi -elf module.elf && echo built ... module.cxi)
clean:
	@rm -rf build build-test *.elf *.3dsx *.smdh ../romfs/module.cxi
else
OFILES := $(patsubst %.c,%.o,$(patsubst %.s,%.o,$(SHARED) $(OWN)))
CFLAGS += -I$(TOPDIR)/source -I$(TOPDIR)/../common -I$(CTRULIB)/include
LIBPATHS := -L$(CTRULIB)/lib
strip_enc.o: CFLAGS += -O3 -Wno-parentheses
$(if $(TEST),$(OUTPUT).3dsx,$(OUTPUT).elf): 
$(OUTPUT).3dsx: $(OUTPUT).elf
$(OUTPUT).elf: $(OFILES)
-include $(DEPSDIR)/*.d
endif
