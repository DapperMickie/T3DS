include $(DEVKITPRO)/devkitARM/3ds_rules
TS = libts3ds-src
PORT = $(DEVKITPRO)/portlibs/3ds
CTRU = $(DEVKITPRO)/libctru
ARCH = -march=armv6k -mtune=mpcore -mfloat-abi=hard -mtp=soft
all: T3DS.3dsx

T3DS.elf: main.c live.h voice.h roots.inc $(TS)/build/3ds/libts3ds.a
	$(CC) $(ARCH) -D__3DS__ -O2 -Wall -Wextra -Werror -mword-relocations -ffunction-sections -I$(PORT)/include -I$(TS)/include -I$(CTRU)/include -specs=3dsx.specs -Wl,--gc-sections $< -L$(TS)/build/3ds -L$(PORT)/lib -L$(CTRU)/lib -lwslay -ljansson -lts3ds -lmbedtls -lmbedx509 -lmbedcrypto -lctru -lm -o $@

T3DS.smdh: assets/t3.png Makefile
	smdhtool --create "T3DS" "T3 Code over Tailscale" "DapperMickie" assets/t3.png $@

T3DS.3dsx: T3DS.elf T3DS.smdh
	3dsxtool $< $@ --smdh=T3DS.smdh

cia: T3DS.elf T3DS.smdh
	makerom -f cia -o T3DS.cia -target t -exefslogo -elf T3DS.elf -rsf app.rsf -icon T3DS.smdh
