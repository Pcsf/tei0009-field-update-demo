CC ?= cc
CFLAGS ?= -std=c11 -O2 -Wall -Wextra -Werror -pedantic
SOURCES := test_bootstate.c ../../updater/sw/flashprobe/bootstate.c \
           ../../updater/sw/flashprobe/crc32.c

.PHONY: all test clean
all: test

test: test_bootstate
	./test_bootstate

test_bootstate: $(SOURCES)
	$(CC) $(CFLAGS) -I../../updater/sw/flashprobe $(SOURCES) -o $@

clean:
	rm -f test_bootstate
