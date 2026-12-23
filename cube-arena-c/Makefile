# Cube Arena - build helper.
# Copyright (C) 2026 Dmitry Gustenev (Dimasi4ek229). All rights reserved.
#
#   make            headless runner (no window, writes PPM snapshots)
#   make sdl        windowed Linux/desktop build (needs: sudo apt install libsdl2-dev)
#   make windows    CubeArena.exe via zig (needs: pip install ziglang)
#   make wasm       web/cube_arena.wasm via zig
#   make shot       render docs/screenshot.ppm with the headless runner
#   make clean

CC      ?= cc
CFLAGS  ?= -std=c99 -O2 -Wall -Wextra
ZIG     ?= zig

CORE = src/arena.c

all: headless

headless: $(CORE) src/headless_main.c src/arena.h src/font5x7.h
	$(CC) $(CFLAGS) -o CubeArenaHeadless $(CORE) src/headless_main.c

sdl: $(CORE) src/platform_sdl.c src/arena.h src/font5x7.h
	$(CC) $(CFLAGS) -o CubeArena $(CORE) src/platform_sdl.c `pkg-config --cflags --libs sdl2` -lm

windows: $(CORE) src/platform_win.c src/arena.h src/font5x7.h
	$(ZIG) cc -target x86_64-windows-gnu -O2 -Wall -Wextra -o CubeArena.exe \
	    $(CORE) src/platform_win.c -luser32 -lkernel32 -lgdi32

wasm: $(CORE) src/wasm_main.c src/arena.h src/font5x7.h
	$(ZIG) cc -target wasm32-freestanding -O2 -Wall -Wextra -nostdlib \
	    -Wl,--no-entry -o web/cube_arena.wasm $(CORE) src/wasm_main.c

shot: headless
	./CubeArenaHeadless docs/screenshot.ppm 11

clean:
	rm -f CubeArenaHeadless CubeArena CubeArena.exe docs/screenshot.ppm

.PHONY: all sdl windows wasm shot clean
