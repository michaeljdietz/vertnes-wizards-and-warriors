CC     ?= cc
CFLAGS ?= -O2 -Wall -Wextra

# Tests only: the vertical NES core's source folder, and your own game file.
CORE ?= ../vertical-nes-libretro
ROM  ?= wizards.nes
FRAMES ?= 2000
CORE_C = $(filter-out %/libretro_core.c,$(wildcard $(CORE)/src/*.c))
CORE_I = -I$(CORE) -I$(CORE)/include -I$(CORE)/src

all: ww_transform

ww_transform: ww_transform.c sha1.c sha1.h
	$(CC) $(CFLAGS) -o $@ ww_transform.c sha1.c

build/%: tests/%.c
	@test -f "$(CORE)/src/libretro_core.c" || { echo "Core source not found. Use: make test CORE=/path/to/core ROM=/path/to/game.nes"; exit 1; }
	@mkdir -p build
	$(CC) -O2 -w $(CORE_I) -o $@ $< $(CORE_C)

test: ww_transform build/v3_avatar_suite build/compare_with_original
	./ww_transform "$(ROM)" build/vertical.nes
	./build/v3_avatar_suite build/vertical.nes
	./build/compare_with_original "$(ROM)" build/vertical.nes $(FRAMES)

clean:
	rm -rf ww_transform build

.PHONY: all test clean
