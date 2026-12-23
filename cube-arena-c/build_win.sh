#!/bin/sh
# Builds CubeArena.exe (Windows x86_64) from the C sources with zig cc.
# Needs zig:  pip install ziglang   (or install the zig binary)
# Copyright (C) 2026 Dmitry Gustenev (Dimasi4ek229). All rights reserved.
set -e
cd "$(dirname "$0")"

if command -v zig >/dev/null 2>&1; then
    ZIG="zig cc"
elif python3 -m ziglang version >/dev/null 2>&1; then
    ZIG="python3 -m ziglang cc"
else
    echo "zig not found: pip install ziglang" >&2
    exit 1
fi

# shellcheck disable=SC2086
$ZIG -target x86_64-windows-gnu -O2 -Wall -Wextra \
    -o CubeArena.exe src/arena.c src/platform_win.c \
    -luser32 -lkernel32 -lgdi32
echo "built CubeArena.exe"
