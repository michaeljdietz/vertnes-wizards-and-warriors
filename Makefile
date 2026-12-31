CC     ?= cc
CFLAGS ?= -O2 -Wall -Wextra

# Tests only: the vertical NES core's source folder, and your own game file.
CORE ?= ../vertnes-libretro
ROM  ?= wizards.nes
FRAMES ?= 2000
CORE_C = $(filter-out %/libretro_core.c,$(wildcard $(CORE)/src/*.c))
CORE_I = -I$(CORE) -I$(CORE)/include -I$(CORE)/src

all: ww_transform

SOURCES = ww_transform.c asm6502.c sha1.c

ww_transform: $(SOURCES) asm6502.h sha1.h build/runtime_s.h
	$(CC) $(CFLAGS) -Ibuild -o $@ $(SOURCES)

# The added game code as a C string
build/runtime_s.h: runtime.s
	@mkdir -p build
	(echo 'static const char RUNTIME_SOURCE[] ='; sed 's/"/\\"/g; s/.*/"&\\n"/' runtime.s; echo ';') > $@

build/%: tests/%.c tests/harness.h
	@test -f "$(CORE)/src/libretro_core.c" || { echo "Core source not found. Use: make test CORE=/path/to/core ROM=/path/to/game.nes"; exit 1; }
	@mkdir -p build
	$(CC) -O2 -w $(CORE_I) -o $@ $< $(CORE_C)

test: ww_transform build/rooms build/compare_with_original build/pop_in build/seams build/jumping
	./ww_transform "$(ROM)" build/vertical.nes
	./build/rooms build/vertical.nes
	./build/compare_with_original "$(ROM)" build/vertical.nes $(FRAMES)
	./build/pop_in "$(ROM)" build/vertical.nes $(FRAMES)
	./build/seams build/vertical.nes $(FRAMES)
	./build/jumping build/vertical.nes

clean:
	rm -rf ww_transform build

.PHONY: all test clean
