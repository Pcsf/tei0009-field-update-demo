CC ?= cc
CFLAGS ?= -std=c11 -O2 -Wall -Wextra -Werror -pedantic

.PHONY: all test clean
all: test

test: test_manifest
	./test_manifest

test_manifest: test_manifest.c ../../updater/sw/flashprobe/manifest.c ../../updater/sw/flashprobe/manifest.h
	$(CC) $(CFLAGS) -I../../updater/sw/flashprobe test_manifest.c \
		../../updater/sw/flashprobe/manifest.c -o $@

clean:
	rm -f test_manifest
