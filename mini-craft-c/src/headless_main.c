/*
 * Mini Craft - headless runner: no window, writes a PPM snapshot and
 * runs a small break/place self-test. Copyright (C) 2026 Dmitry
 * Gustenev (Dimasi4ek229). All rights reserved.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "craft.h"

static uint32_t g_fb[1280 * 720];

static int write_ppm(const char *path, const uint32_t *fb, int w, int h) {
    FILE *f = fopen(path, "wb");
    int x, y;
    if (!f) return 0;
    fprintf(f, "P6\n%d %d\n255\n", w, h);
    for (y = 0; y < h; y++) {
        for (x = 0; x < w; x++) {
            uint32_t p = fb[y * w + x];
            fputc((int)((p >> 16) & 0xFFu), f);
            fputc((int)((p >> 8) & 0xFFu), f);
            fputc((int)(p & 0xFFu), f);
        }
    }
    fclose(f);
    return 1;
}

int main(int argc, char **argv) {
    Craft c;
    const char *path = argc > 1 ? argv[1] : "/tmp/minicraft.ppm";
    int frames = argc > 2 ? atoi(argv[2]) : 0;
    int i;
    float spawn_x, spawn_y, spawn_z;
    int ok;

    memset(&c, 0, sizeof(c));
    craft_init(&c, g_fb, 960, 540);
    spawn_x = c.px; spawn_y = c.py; spawn_z = c.pz;

    /* Self-test: look down and break the block under the crosshair. */
    c.pitch = -1.0f;
    for (i = 0; i < 40; i++) craft_frame(&c, 1.0f / 60.0f, CK_BREAK, 0.0f, 0.0f);
    /* Place a block back where we aim. */
    if (c.placed == 0) {
        c.px = spawn_x; c.py = spawn_y + 1.0f; c.pz = spawn_z - 2.0f;
        c.pitch = -0.55f;
        c.vx = c.vy = c.vz = 0.0f;
        for (i = 0; i < 40; i++) craft_frame(&c, 1.0f / 60.0f, CK_PLACE, 0.0f, 0.0f);
    }
    ok = (c.broken >= 1 && c.placed >= 1);
    {
        int broken_n = c.broken, placed_n = c.placed;
        /* Pristine world for the snapshot (tests dug holes in it). */
        craft_init(&c, g_fb, 960, 540);
        c.broken = broken_n;
        c.placed = placed_n;
    }
    /* Spawn view for the snapshot (yaw may be passed as argv[3]). */
    c.vx = c.vy = c.vz = 0.0f;
    c.yaw = argc > 3 ? (float)atof(argv[3]) : 2.4f;
    c.pitch = -0.15f;
    if (frames <= 0) frames = 30;
    for (i = 0; i < frames; i++) craft_frame(&c, 1.0f / 60.0f, 0, 0.0f, 0.0f);
    craft_render(&c);
    /* Composite the HUD overlay so the snapshot looks like gameplay. */
    {
        static uint32_t ov[960 * 540];
        int x, y;
        craft_render_overlay(&c, ov);
        for (y = 0; y < 540; y++) {
            for (x = 0; x < 960; x++) {
                uint32_t o = ov[y * 960 + x];
                float a = (float)((o >> 24) & 0xFFu) / 255.0f;
                uint32_t d;
                if (a <= 0.0f) continue;
                d = g_fb[y * 960 + x];
                g_fb[y * 960 + x] = 0xFF000000u |
                    (uint32_t)((float)((o >> 16) & 0xFFu) * a +
                               (float)((d >> 16) & 0xFFu) * (1.0f - a)) << 16 |
                    (uint32_t)((float)((o >> 8) & 0xFFu) * a +
                               (float)((d >> 8) & 0xFFu) * (1.0f - a)) << 8 |
                    (uint32_t)((float)(o & 0xFFu) * a +
                               (float)(d & 0xFFu) * (1.0f - a));
            }
        }
    }

    if (!write_ppm(path, g_fb, 960, 540)) {
        printf("shot=FAILED cannot write %s\n", path);
        return 1;
    }
    printf("shot=%s broken=%d placed=%d target=%d pos=%.1f,%.1f,%.1f selftest=%s\n",
           path, c.broken, c.placed, c.has_target,
           (double)c.px, (double)c.py, (double)c.pz, ok ? "PASS" : "FAIL");
    return ok ? 0 : 2;
}
