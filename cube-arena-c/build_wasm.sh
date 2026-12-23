#!/bin/sh
# Builds web/cube_arena.wasm from the C sources.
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
$ZIG -target wasm32-freestanding -O2 -Wall -Wextra -nostdlib \
    -Wl,--no-entry -o web/cube_arena.wasm \
    src/arena.c src/wasm_main.c
echo "built web/cube_arena.wasm"
