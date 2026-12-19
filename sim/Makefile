CC ?= cc
CFLAGS ?= -O2 -g
LDLIBS ?= -ljansson -lm

out/t3ds: runner.c $(wildcard *.h) include/3ds.h ../main.c $(wildcard ../*.h)
	mkdir -p out
	$(CC) -std=c11 -Iinclude -Wall -Wextra -Werror $(CFLAGS) $< $(LDLIBS) -lz -o $@

test: out/t3ds
	cd out && ./t3ds --test

.PHONY: test
