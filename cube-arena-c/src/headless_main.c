/*
 * Headless runner: simulates the game without a window and writes
 * the final frame as a PPM image. Useful for smoke tests and CI.
 * Copyright (C) 2026 Dmitry Gustenev (Dimasi4ek229). All rights reserved.
 *
 * Usage: CubeArenaHeadless [output.ppm] [seconds]
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "arena.h"

static Arena g_arena;
static uint32_t *g_fb;

static int write_ppm(const char *path, int w, int h) {
    FILE *f = fopen(path, "wb");
    int x, y;
    if (!f) return -1;
    fprintf(f, "P6\n%d %d\n255\n", w, h);
    for (y = 0; y < h; y++) {
        for (x = 0; x < w; x++) {
            uint32_t px = g_fb[y * w + x];
            unsigned char rgb[3];
            rgb[0] = (unsigned char)((px >> 16) & 0xFFu);
            rgb[1] = (unsigned char)((px >> 8) & 0xFFu);
            rgb[2] = (unsigned char)(px & 0xFFu);
            fwrite(rgb, 1, 3, f);
        }
    }
    fclose(f);
    return 0;
}

int main(int argc, char **argv) {
    const char *out = "shot.ppm";
    float seconds = 11.0f;
    float t = 0.0f;
    const float dt = 1.0f / 60.0f;
    int w = 960, h = 540;

    if (argc > 1) out = argv[1];
    if (argc > 2) seconds = (float)atof(argv[2]);
    if (seconds <= 0.0f) seconds = 11.0f;

    g_fb = (uint32_t *)malloc((size_t)w * (size_t)h * sizeof(uint32_t));
    if (!g_fb) { fprintf(stderr, "out of memory\n"); return 1; }
    memset(&g_arena, 0, sizeof(g_arena));
    arena_init(&g_arena, g_fb, w, h);

    /* Snapshot viewpoint: stand at the south-east side looking toward
     * the centre, let the first bots walk into the frame, then throw
     * one punch so the final picture shows a lively scene. */
    g_arena.px = 4.0f;
    g_arena.pz = 17.0f;
    g_arena.yaw = 0.45f;
    while (t < seconds) {
        uint32_t keys = 0;
        if (t > seconds - 0.22f) keys |= AK_SPACE;
        arena_frame(&g_arena, dt, keys, 0.0f, 0.0f);
        (void)arena_sfx_take(&g_arena);
        t += dt;
    }
    arena_render(&g_arena);

    if (write_ppm(out, w, h) != 0) {
        fprintf(stderr, "cannot write %s\n", out);
        free(g_fb);
        return 1;
    }
    {
        int alive = 0, i;
        for (i = 0; i < ARENA_MAX_BOTS; i++)
            if (g_arena.bots[i].active) alive++;
        printf("shot=%s time=%.2f player_hp=%.0f score=%d wave=%d kills=%d state=%d bots=%d queue=%d pos=%.1f,%.1f yaw=%.2f\n",
               out, (double)t, (double)g_arena.hp, g_arena.score, g_arena.wave,
               g_arena.kills, g_arena.state, alive, g_arena.spawn_queue, (double)g_arena.px, (double)g_arena.pz, (double)g_arena.yaw);
    }
    free(g_fb);
    return 0;
}
