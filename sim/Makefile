CC ?= cc
CFLAGS ?= -O2 -g
LDLIBS ?= -ljansson -lm

VTERM_OUT = out/vterm
VTERM_FLAGS = $(CFLAGS)
include ../third_party/vterm.mk

out/t3ds: runner.c $(VTERM_OBJS) ../third_party/md4c/md4c.c ../third_party/md4c/md4c.h $(wildcard *.h) include/3ds.h ../src/main.c $(wildcard ../src/*.h) ../src/assets.S ../assets/icons.inc ../assets/ui.bin Makefile
	mkdir -p out
	$(CC) -std=c11 -Iinclude -I.. -Wall -Wextra -Werror $(CFLAGS) $(VTERM_INC) -DT3DS_ASSETS_FROM_SIM $< ../third_party/md4c/md4c.c ../src/assets.S $(VTERM_OBJS) $(LDLIBS) -lz -o $@

test: out/t3ds
	cd out && ./t3ds --test

out/preview-wire: preview-wire.c transport-fixture.h include/3ds.h ../src/socket.h ../src/preview-stream.h ../src/browser-stream.h ../src/device-wire.h Makefile
	mkdir -p out
	$(CC) -std=c11 -Iinclude -I.. -Wall -Wextra -Werror $(CFLAGS) $< $(LDLIBS) -lwslay -lmbedcrypto -ljpeg -lpng -lz -lm -o $@

test-wire: out/preview-wire
	./out/preview-wire

.PHONY: test test-wire
