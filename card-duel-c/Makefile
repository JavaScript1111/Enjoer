# Card Duel - build helper.
# Copyright (C) 2026 Dmitry Gustenev (Dimasi4ek229). All rights reserved.
# Pure C99 + Vulkan: the windowed build is Win32 + Vulkan only.
#
#   make            headless runner (no window, autoplays a full game)
#   make win_vk     CardDuelVK.exe (Win32 + Vulkan via zig; no Vulkan SDK
#                   needed - entry points are loaded dynamically)
#   make shot       render docs/screenshot.ppm with the headless runner
#   make clean

CC      ?= cc
CFLAGS  ?= -std=c99 -O2 -Wall -Wextra
ZIG     ?= zig

CORE = src/duel.c

all: headless

headless: $(CORE) src/headless_main.c src/duel.h src/font_outlines.h
	$(CC) $(CFLAGS) -o CardDuelHeadless $(CORE) src/headless_main.c -lm

win_vk: $(CORE) src/vk_render.c src/platform_win_vk.c src/duel.h src/duel_shaders.h
	$(ZIG) cc -target x86_64-windows-gnu -std=c99 -O2 -Wall -Wextra -o CardDuelVK.exe \
	    $(CORE) src/vk_render.c src/platform_win_vk.c -luser32 -lkernel32 -lm

shot: headless
	./CardDuelHeadless docs/screenshot.ppm

clean:
	rm -f CardDuelHeadless CardDuelVK.exe docs/screenshot.ppm

.PHONY: all win_vk shot clean
