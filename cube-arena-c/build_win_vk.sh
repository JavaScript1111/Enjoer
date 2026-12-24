#!/bin/sh
# Build CubeArenaVK.exe (Win32 + Vulkan, C99) with zig cc.
# No Vulkan SDK needed: entry points are loaded dynamically from
# vulkan-1.dll and the headers are vendored in src/vk/
# (Khronos, Apache-2.0 OR MIT). Needs a Vulkan driver at runtime.
set -eu
cd "$(dirname "$0")"
ZIG="${ZIG:-zig}"
"$ZIG" cc -target x86_64-windows-gnu -std=c99 -O2 -Wall -Wextra \
    -o CubeArenaVK.exe src/arena.c src/vk_render.c src/platform_win_vk.c \
    -luser32 -lkernel32 -lm
echo "built CubeArenaVK.exe"
