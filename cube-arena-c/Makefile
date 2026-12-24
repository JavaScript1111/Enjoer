# Cube Arena - build helper.
# Copyright (C) 2026 Dmitry Gustenev (Dimasi4ek229). All rights reserved.
# Pure C99 + Vulkan: the windowed build is Win32 + Vulkan only.
#
#   make            headless runner (no window, writes PPM snapshots)
#   make win_vk     CubeArenaVK.exe (Win32 + Vulkan via zig; no Vulkan SDK
#                   needed - entry points are loaded dynamically)
#   make shot       render docs/screenshot.ppm with the headless runner
#   make clean

CC      ?= cc
CFLAGS  ?= -std=c99 -O2 -Wall -Wextra
ZIG     ?= zig

CORE = src/arena.c

all: headless

headless: $(CORE) src/headless_main.c src/arena.h src/font_outlines.h
	$(CC) $(CFLAGS) -o CubeArenaHeadless $(CORE) src/headless_main.c

win_vk: $(CORE) src/vk_render.c src/platform_win_vk.c src/arena.h src/arena_shaders.h
	$(ZIG) cc -target x86_64-windows-gnu -O2 -Wall -Wextra -o CubeArenaVK.exe \
	    $(CORE) src/vk_render.c src/platform_win_vk.c -luser32 -lkernel32 -lm

shot: headless
	./CubeArenaHeadless docs/screenshot.ppm 11

clean:
	rm -f CubeArenaHeadless CubeArenaVK.exe docs/screenshot.ppm

.PHONY: all win_vk shot clean
