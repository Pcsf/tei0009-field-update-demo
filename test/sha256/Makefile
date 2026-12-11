CC ?= cc
CFLAGS ?= -std=c11 -O2 -Wall -Wextra -Werror -pedantic
SOURCES := test_sha256.c ../../updater/sw/flashprobe/sha256.c

.PHONY: all test clean
all: test

test: test_sha256
	./test_sha256

test_sha256: $(SOURCES)
	$(CC) $(CFLAGS) -I../../updater/sw/flashprobe $(SOURCES) -o $@

clean:
	rm -f test_sha256
