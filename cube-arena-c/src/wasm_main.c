/*
 * WebAssembly entry points for the browser build.
 * Copyright (C) 2026 Dmitry Gustenev (Dimasi4ek229). All rights reserved.
 *
 * Freestanding module: no imports. The page reads pixels straight
 * from the exported linear memory and uploads them to a <canvas>.
 * Build with build_wasm.sh (zig cc, wasm32-freestanding).
 */
#include "arena.h"
#include <stddef.h>
#include <stdint.h>

#define WA_MAX_W 1280
#define WA_MAX_H 720

static Arena g_arena;
static uint32_t g_fb[WA_MAX_W * WA_MAX_H];

/* The freestanding runtime may emit calls to these; provide them. */
void *memset(void *dst, int c, size_t n) {
    unsigned char *p = (unsigned char *)dst;
    size_t i;
    for (i = 0; i < n; i++) p[i] = (unsigned char)c;
    return dst;
}
void *memcpy(void *dst, const void *src, size_t n) {
    unsigned char *d = (unsigned char *)dst;
    const unsigned char *s = (const unsigned char *)src;
    size_t i;
    for (i = 0; i < n; i++) d[i] = s[i];
    return dst;
}
void *memmove(void *dst, const void *src, size_t n) {
    unsigned char *d = (unsigned char *)dst;
    const unsigned char *s = (const unsigned char *)src;
    size_t i;
    if (d < s) {
        for (i = 0; i < n; i++) d[i] = s[i];
    } else {
        for (i = n; i > 0; i--) d[i - 1] = s[i - 1];
    }
    return dst;
}
int memcmp(const void *a, const void *b, size_t n) {
    const unsigned char *x = (const unsigned char *)a;
    const unsigned char *y = (const unsigned char *)b;
    size_t i;
    for (i = 0; i < n; i++) {
        if (x[i] != y[i]) return (int)x[i] - (int)y[i];
    }
    return 0;
}

__attribute__((export_name("wa_init")))
void wa_init(int w, int h) {
    if (w < 16) w = 16;
    if (h < 16) h = 16;
    if (w > WA_MAX_W) w = WA_MAX_W;
    if (h > WA_MAX_H) h = WA_MAX_H;
    memset(&g_arena, 0, sizeof(g_arena));
    arena_init(&g_arena, g_fb, w, h);
    arena_render(&g_arena);
}

__attribute__((export_name("wa_frame")))
void wa_frame(float dt, uint32_t keys, float mouse_dx, float mouse_dy) {
    arena_frame(&g_arena, dt, keys, mouse_dx, mouse_dy);
    arena_render(&g_arena);
}

__attribute__((export_name("wa_pixels")))
uint32_t wa_pixels(void) {
    return (uint32_t)(uintptr_t)g_fb;
}

__attribute__((export_name("wa_sfx")))
int wa_sfx(void) {
    return arena_sfx_take(&g_arena);
}
