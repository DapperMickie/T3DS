include $(DEVKITPRO)/devkitARM/3ds_rules
TS = libts3ds-0.1.0-3ds
PORT = $(DEVKITPRO)/portlibs/3ds
CTRU = $(DEVKITPRO)/libctru
ARCH = -march=armv6k -mtune=mpcore -mfloat-abi=hard -mtp=soft
CPPFLAGS += -I. -I$(PORT)/include -I$(TS)/include -I$(CTRU)/include
all: T3DS.3dsx

VTERM_OUT = build/vterm
VTERM_FLAGS = $(ARCH) $(CPPFLAGS) -D__3DS__ -O2 -mword-relocations
include third_party/vterm.mk

QR = $(wildcard third_party/quirc/*.c)
build/qrcodegen.o: third_party/qrcodegen/qrcodegen.c third_party/qrcodegen/qrcodegen.h Makefile
	@mkdir -p $(@D)
	$(CC) $(VTERM_FLAGS) -std=gnu11 -ffunction-sections -c $< -o $@

T3DS.elf: src/main.c src/assets.S assets/ui.bin assets/icons.inc $(wildcard src/*.h) $(QR) build/qrcodegen.o third_party/md4c/md4c.c third_party/md4c/md4c.h $(wildcard third_party/quirc/*.h) src/roots.inc $(VTERM_OBJS) Makefile
	$(CC) $(ARCH) $(CPPFLAGS) $(VTERM_INC) -D__3DS__ -O2 -Wall -Wextra -Werror -mword-relocations -ffunction-sections -specs=3dsx.specs -Wl,--gc-sections $< src/assets.S third_party/md4c/md4c.c build/qrcodegen.o $(QR) $(VTERM_OBJS) -L$(TS)/lib -L$(PORT)/lib -L$(CTRU)/lib -lwslay -ljansson -lts3ds -lmbedtls -lmbedx509 -lmbedcrypto -ljpeg -lpng -lz -lctru -lm -o $@

T3DS.smdh: assets/t3.png Makefile
	smdhtool --create "T3DS" "T3 Code over Tailscale" "DapperMickie" assets/t3.png $@

T3DS.3dsx: T3DS.elf T3DS.smdh
	3dsxtool $< $@ --smdh=T3DS.smdh

cia: T3DS.elf T3DS.smdh
	makerom -f cia -o T3DS.cia -target t -exefslogo -elf T3DS.elf -rsf app.rsf -icon T3DS.smdh
