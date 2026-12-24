/*
 * Mini Craft core: voxel world, physics, raycast, renderers.
 * Copyright (C) 2026 Dmitry Gustenev (Dimasi4ek229). All rights reserved.
 * Original code written from scratch for this project (see craft.h).
 */
#include "craft.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "font_outlines.h"

/* ------------------------------------------------------------------ */
/* Small helpers                                                      */
/* ------------------------------------------------------------------ */

static float clampf_(float v, float lo, float hi) {
    return v < lo ? lo : (v > hi ? hi : v);
}

static uint32_t pack_col(int r, int g, int b) {
    r = r < 0 ? 0 : (r > 255 ? 255 : r);
    g = g < 0 ? 0 : (g > 255 ? 255 : g);
    b = b < 0 ? 0 : (b > 255 ? 255 : b);
    return ((uint32_t)r << 16) | ((uint32_t)g << 8) | (uint32_t)b;
}

static int g_alpha_mode = 0; /* straight-alpha compositing (HUD overlay) */

static void blend_px(Craft *c, int x, int y, uint32_t col, float alpha) {
    uint32_t cur, mixed;
    if (x < 0 || y < 0 || x >= c->fw || y >= c->fh) return;
    if (alpha <= 0.0f) return;
    if (g_alpha_mode) {
        float da, sa, oa, ia;
        cur = c->fb[y * c->fw + x];
        da = (float)((cur >> 24) & 0xFFu) * (1.0f / 255.0f);
        sa = clampf_(alpha, 0.0f, 1.0f);
        oa = sa + da * (1.0f - sa);
        ia = da * (1.0f - sa);
        if (oa <= 0.001f) { c->fb[y * c->fw + x] = 0; return; }
        mixed = pack_col(
            (int)(((float)((col >> 16) & 0xFFu) * sa +
                   (float)((cur >> 16) & 0xFFu) * ia) / oa),
            (int)(((float)((col >> 8) & 0xFFu) * sa +
                   (float)((cur >> 8) & 0xFFu) * ia) / oa),
            (int)(((float)(col & 0xFFu) * sa +
                   (float)(cur & 0xFFu) * ia) / oa));
        c->fb[y * c->fw + x] = ((uint32_t)(int)(oa * 255.0f + 0.5f) << 24) | mixed;
        return;
    }
    cur = c->fb[y * c->fw + x];
    if (alpha >= 1.0f) {
        c->fb[y * c->fw + x] = 0xFF000000u | col;
        return;
    }
    {
        float ia = 1.0f - alpha;
        mixed = pack_col(
            (int)((float)((col >> 16) & 0xFFu) * alpha +
                  (float)((cur >> 16) & 0xFFu) * ia),
            (int)((float)((col >> 8) & 0xFFu) * alpha +
                  (float)((cur >> 8) & 0xFFu) * ia),
            (int)((float)(col & 0xFFu) * alpha +
                  (float)(cur & 0xFFu) * ia));
        c->fb[y * c->fw + x] = 0xFF000000u | mixed;
    }
}

static void blend_rect(Craft *c, int x, int y, int w, int h, uint32_t col, float alpha) {
    int i, j;
    for (j = y; j < y + h; j++)
        for (i = x; i < x + w; i++)
            blend_px(c, i, j, col, alpha);
}

static void rect_outline(Craft *c, int x, int y, int w, int h, uint32_t col, int t) {
    int i, j;
    for (j = 0; j < t; j++) {
        blend_rect(c, x, y + j, w, 1, col, 1.0f);
        blend_rect(c, x, y + h - 1 - j, w, 1, col, 1.0f);
        blend_rect(c, x + j, y, 1, h, col, 1.0f);
        blend_rect(c, x + w - 1 - j, y, 1, h, col, 1.0f);
        (void)i;
    }
}

static const CAFontGlyph *find_glyph(uint32_t cp) {
    int i;
    for (i = 0; i < CA_FONT_GLYPH_COUNT; i++)
        if (CA_FONT_GLYPHS[i].cp == cp) return &CA_FONT_GLYPHS[i];
    return 0;
}

static int utf8_decode(const char *s, uint32_t *cp) {
    unsigned char c = (unsigned char)s[0];
    if (c < 0x80) { *cp = c; return 1; }
    if ((c & 0xE0) == 0xC0 && s[1]) {
        *cp = ((uint32_t)(c & 0x1F) << 6) | (uint32_t)((unsigned char)s[1] & 0x3F);
        return 2;
    }
    if ((c & 0xF0) == 0xE0 && s[1] && s[2]) {
        *cp = ((uint32_t)(c & 0x0F) << 12) | ((uint32_t)((unsigned char)s[1] & 0x3F) << 6) |
              (uint32_t)((unsigned char)s[2] & 0x3F);
        return 3;
    }
    if ((c & 0xF8) == 0xF0 && s[1] && s[2] && s[3]) {
        *cp = ((uint32_t)(c & 0x07) << 18) | ((uint32_t)((unsigned char)s[1] & 0x3F) << 12) |
              ((uint32_t)((unsigned char)s[2] & 0x3F) << 6) | (uint32_t)((unsigned char)s[3] & 0x3F);
        return 4;
    }
    *cp = '?';
    return 1;
}

/* scale=1 -> 10px em (caps ~7px, like the old 5x7 cell height). */
static float font_factor(int scale) {
    return (10.0f * (float)scale) / (float)CA_FONT_UPM;
}

static int text_width(const char *s, int scale) {
    float f = font_factor(scale);
    float w = 0.0f;
    const char *p = s;
    while (*p) {
        uint32_t cp;
        int n = utf8_decode(p, &cp);
        const CAFontGlyph *g;
        p += n;
        g = find_glyph(cp);
        if (!g) g = find_glyph('?');
        w += g ? (float)g->advance * f : 5.0f * (float)scale;
    }
    return (int)(w + 0.5f);
}

typedef struct { float x; int dir; } ACross;
static float g_glyph_px[1024][2];
static float g_glyph_alpha[512];
static ACross g_cross[512];

static void raster_glyph(Craft *a, const CAFontGlyph *g, float origin_x,
                         float baseline, float f, uint32_t col) {
    float bw = (float)(g->maxx - g->minx);
    float bh = (float)(g->maxy - g->miny);
    int i, row, ss, width;
    int x0, x1, y0, y1;
    if (!g->pts || g->npts < 3 || g->npts > 1024) return;
    if (bw <= 0.0f || bh <= 0.0f) return;

    for (i = 0; i < g->npts; i++) {
        float fx = (float)g->minx + (float)g->pts[2 * i] * (bw / 255.0f);
        float fy = (float)g->miny + (float)g->pts[2 * i + 1] * (bh / 255.0f);
        g_glyph_px[i][0] = origin_x + fx * f;
        g_glyph_px[i][1] = baseline - fy * f;
    }
    x0 = (int)floorf(g_glyph_px[0][0]);
    x1 = x0;
    y0 = (int)floorf(g_glyph_px[0][1]);
    y1 = y0;
    for (i = 1; i < g->npts; i++) {
        int px = (int)floorf(g_glyph_px[i][0]);
        int py = (int)floorf(g_glyph_px[i][1]);
        if (px < x0) x0 = px;
        if (px > x1) x1 = px;
        if (py < y0) y0 = py;
        if (py > y1) y1 = py;
    }
    x1 += 1;
    y1 += 1;
    width = x1 - x0;
    if (width <= 0 || width > 512) return;
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > a->fw) x1 = a->fw;
    if (y1 > a->fh) y1 = a->fh;

    for (row = y0; row < y1; row++) {
        int px, k;
        for (px = 0; px < width; px++) g_glyph_alpha[px] = 0.0f;
        for (ss = 0; ss < 4; ss++) {
            float sy = (float)row + ((float)ss + 0.5f) * 0.25f;
            int nc = 0;
            /* walk contours (starts[] ends with the total point count) */
            {
                int c, e;
                int ncont = 0;
                if (g->starts) {
                    while (ncont < 512 && (int)g->starts[ncont] < (int)g->npts)
                        ncont++;
                }
                for (c = 0; c < ncont; c++) {
                    int s0 = (int)g->starts[c];
                    int s1 = (int)g->starts[c + 1];
                    for (e = s0; e < s1; e++) {
                        int e2 = (e + 1 < s1) ? e + 1 : s0;
                        float ey1 = g_glyph_px[e][1];
                        float ey2 = g_glyph_px[e2][1];
                        if ((ey1 <= sy && sy < ey2) || (ey2 <= sy && sy < ey1)) {
                            float t = (sy - ey1) / (ey2 - ey1);
                            if (nc < 512) {
                                g_cross[nc].x = g_glyph_px[e][0] +
                                    (g_glyph_px[e2][0] - g_glyph_px[e][0]) * t;
                                g_cross[nc].dir = ey2 > ey1 ? 1 : -1;
                                nc++;
                            }
                        }
                    }
                }
            }
            if (nc < 2) continue;
            /* insertion sort by x */
            for (k = 1; k < nc; k++) {
                ACross tmp = g_cross[k];
                int m = k - 1;
                while (m >= 0 && g_cross[m].x > tmp.x) {
                    g_cross[m + 1] = g_cross[m];
                    m--;
                }
                g_cross[m + 1] = tmp;
            }
            {
                int winding = 0;
                float prev_x = g_cross[0].x;
                for (k = 0; k < nc; k++) {
                    float cx = g_cross[k].x;
                    if (winding != 0 && cx > prev_x) {
                        int px0 = (int)floorf(prev_x);
                        int px1 = (int)floorf(cx);
                        int q;
                        if (px0 < x0) px0 = x0;
                        if (px1 >= x1) px1 = x1 - 1;
                        for (q = px0; q <= px1; q++) {
                            float cov = fminf(cx, (float)(q + 1)) - fmaxf(prev_x, (float)q);
                            if (cov > 0.0f) {
                                int idx = q - x0;
                                if (idx >= 0 && idx < width)
                                    g_glyph_alpha[idx] += cov * 0.25f;
                            }
                        }
                    }
                    winding += g_cross[k].dir;
                    prev_x = cx;
                }
            }
        }
        for (px = 0; px < width; px++) {
            float al = g_glyph_alpha[px];
            if (al > 0.003f) {
                int gx = x0 + px;
                if (gx >= 0 && gx < a->fw)
                    blend_px(a, gx, row, col, al > 1.0f ? 1.0f : al);
            }
        }
    }
}

static void draw_text(Craft *a, int x, int y, int scale, const char *s, uint32_t col) {
    float f = font_factor(scale);
    float baseline = (float)y + (float)CA_FONT_ASCENT * f;
    float cx = (float)x;
    const char *p = s;
    while (*p) {
        uint32_t cp;
        int n = utf8_decode(p, &cp);
        const CAFontGlyph *g;
        p += n;
        g = find_glyph(cp);
        if (!g) g = find_glyph('?');
        if (g) {
            raster_glyph(a, g, cx, baseline, f, col);
            cx += (float)g->advance * f;
        } else {
            cx += 5.0f * (float)scale;
        }
    }
}

static void draw_text_shadow(Craft *a, int x, int y, int scale, const char *s, uint32_t col) {
    draw_text(a, x + scale, y + scale, scale, s, 0x10131C);
    draw_text(a, x, y, scale, s, col);
}
static void draw_text_center(Craft *a, int y, int scale, const char *s, uint32_t col) {
    draw_text_shadow(a, a->fw / 2 - text_width(s, scale) / 2, y, scale, s, col);
}

/* ------------------------------------------------------------------ */
/* World access                                                       */
/* ------------------------------------------------------------------ */

static int in_world(int x, int y, int z) {
    return x >= 0 && y >= 0 && z >= 0 &&
           x < CB_WORLD_X && y < CB_WORLD_Y && z < CB_WORLD_Z;
}

static int block_idx(int x, int y, int z) {
    return (y * CB_WORLD_Z + z) * CB_WORLD_X + x;
}

int craft_block(const Craft *c, int x, int y, int z) {
    if (!in_world(x, y, z)) return CB_AIR;
    return c->blocks[block_idx(x, y, z)];
}

/* Solid for physics: outside the horizontal bounds are walls, below
 * the world is a floor, above the top is open sky. */
static int solid_at(const Craft *c, int x, int y, int z) {
    if (y < 0) return 1;
    if (y >= CB_WORLD_Y) return 0;
    if (x < 0 || z < 0 || x >= CB_WORLD_X || z >= CB_WORLD_Z) return 1;
    return c->blocks[block_idx(x, y, z)] != CB_AIR;
}

static const char *g_block_names[CB_COUNT] = {
    "", "Трава", "Земля", "Камень", "Дерево", "Доски", "Листва", "Песок"
};

const char *craft_block_name(int block_id) {
    if (block_id < 0 || block_id >= CB_COUNT) return "?";
    return g_block_names[block_id];
}

/* Hotbar palette: slots 1..6. */
static const int g_palette[6] = {
    CB_GRASS, CB_DIRT, CB_STONE, CB_WOOD, CB_PLANKS, CB_LEAVES
};

/* ------------------------------------------------------------------ */
/* World generation                                                   */
/* ------------------------------------------------------------------ */

static uint32_t rng_next(Craft *c) {
    uint32_t x = c->rng;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    c->rng = x;
    return x;
}

static float hash2(int ix, int iz) {
    uint32_t h = (uint32_t)(ix * 374761393 + iz * 668265263);
    h = (h ^ (h >> 13)) * 1274126177u;
    h ^= h >> 16;
    return (float)(h & 0xFFFFu) / 65535.0f;
}

static float value_noise(float x, float z) {
    int ix = (int)floorf(x), iz = (int)floorf(z);
    float fx = x - (float)ix, fz = z - (float)iz;
    float sx = fx * fx * (3.0f - 2.0f * fx);
    float sz = fz * fz * (3.0f - 2.0f * fz);
    float a = hash2(ix, iz), b = hash2(ix + 1, iz);
    float cc = hash2(ix, iz + 1), d = hash2(ix + 1, iz + 1);
    return a + (b - a) * sx + (cc - a) * sz +
           (a - b - cc + d) * sx * sz;
}

static int terrain_height(int x, int z) {
    float h = 10.0f
        + 2.4f * sinf((float)x * 0.16f) * cosf((float)z * 0.14f)
        + 1.7f * sinf((float)x * 0.05f + 2.0f) * sinf((float)z * 0.09f + 0.7f)
        + (value_noise((float)x / 11.0f, (float)z / 11.0f) - 0.5f) * 5.0f
        + (value_noise((float)x / 4.0f, (float)z / 4.0f) - 0.5f) * 1.6f;
    int hi = (int)floorf(h + 0.5f);
    return hi < 4 ? 4 : (hi > 18 ? 18 : hi);
}

static void set_block(Craft *c, int x, int y, int z, int id) {
    if (in_world(x, y, z)) c->blocks[block_idx(x, y, z)] = (uint8_t)id;
}

static void gen_world(Craft *c) {
    static uint8_t heights[CB_WORLD_X * CB_WORLD_Z];
    int x, y, z, i;

    memset(c->blocks, 0, sizeof(c->blocks));
    c->rng = 0xC0FFEE01u;

    for (z = 0; z < CB_WORLD_Z; z++) {
        for (x = 0; x < CB_WORLD_X; x++) {
            int h = terrain_height(x, z);
            int sandy = h <= 7;
            heights[z * CB_WORLD_X + x] = (uint8_t)h;
            for (y = 0; y <= h; y++) {
                int id;
                if (y == 0 || y < h - 3) id = CB_STONE;
                else if (y < h) id = sandy ? CB_SAND : CB_DIRT;
                else id = sandy ? CB_SAND : CB_GRASS;
                set_block(c, x, y, z, id);
            }
        }
    }

    /* Trees. */
    for (z = 3; z < CB_WORLD_Z - 3; z++) {
        for (x = 3; x < CB_WORLD_X - 3; x++) {
            int h, dy, dx, dz;
            if ((rng_next(c) % 150u) != 0u) continue;
            h = heights[z * CB_WORLD_X + x];
            if (h < 8 || craft_block(c, x, h, z) != CB_GRASS) continue;
            for (dy = h + 1; dy <= h + 4; dy++) set_block(c, x, dy, z, CB_WOOD);
            for (dy = h + 3; dy <= h + 5; dy++) {
                int r = dy == h + 5 ? 1 : 2;
                for (dz = -r; dz <= r; dz++) {
                    for (dx = -r; dx <= r; dx++) {
                        if (dy == h + 5 && dx != 0 && dz != 0) continue;
                        if (r == 2 && dx == dz && (dx == 2 || dx == -2) &&
                            (rng_next(c) & 1u)) continue;
                        if (craft_block(c, x + dx, dy, z + dz) == CB_AIR)
                            set_block(c, x + dx, dy, z + dz, CB_LEAVES);
                    }
                }
            }
        }
    }

    /* A few stone boulders. */
    for (i = 0; i < 22; i++) {
        int bx = 2 + (int)(rng_next(c) % (CB_WORLD_X - 4));
        int bz = 2 + (int)(rng_next(c) % (CB_WORLD_Z - 4));
        int bh = heights[bz * CB_WORLD_X + bx];
        set_block(c, bx, bh + 1, bz, CB_STONE);
        if ((rng_next(c) & 1u) && craft_block(c, bx + 1, bh + 1, bz) == CB_AIR)
            set_block(c, bx + 1, bh + 1, bz, CB_STONE);
    }

    /* Spawn at the world centre, standing on the terrain. */
    c->px = (float)(CB_WORLD_X / 2) + 0.5f;
    c->pz = (float)(CB_WORLD_Z / 2) + 0.5f;
    c->py = (float)heights[(CB_WORLD_Z / 2) * CB_WORLD_X + (CB_WORLD_X / 2)] + 1.0f;
    c->yaw = 2.4f;
    c->pitch = -0.15f;
}

/* ------------------------------------------------------------------ */
/* Camera basis (shared by physics raycast and both renderers)        */
/* ------------------------------------------------------------------ */

typedef struct { float x, y, z; } Vec3;

static Vec3 g_right, g_up, g_fwd, g_eye;
static float g_focal = 1.0f;

static Vec3 v3(float x, float y, float z) {
    Vec3 v; v.x = x; v.y = y; v.z = z; return v;
}

static void compute_basis(Craft *c) {
    float sy = sinf(c->yaw), cy = cosf(c->yaw);
    float sp = sinf(c->pitch), cp = cosf(c->pitch);
    g_fwd = v3(-sy * cp, sp, -cy * cp);
    g_right = v3(cy, 0.0f, -sy);
    g_up = v3(g_right.y * g_fwd.z - g_right.z * g_fwd.y,
              g_right.z * g_fwd.x - g_right.x * g_fwd.z,
              g_right.x * g_fwd.y - g_right.y * g_fwd.x);
    g_eye = v3(c->px, c->py + 1.62f, c->pz);
    g_focal = ((float)c->fh * 0.5f) / 0.7673f; /* 75 deg vertical FOV */
}

static Vec3 world_to_cam(Vec3 p) {
    Vec3 d = v3(p.x - g_eye.x, p.y - g_eye.y, p.z - g_eye.z);
    return v3(d.x * g_right.x + d.y * g_right.y + d.z * g_right.z,
              d.x * g_up.x + d.y * g_up.y + d.z * g_up.z,
              d.x * g_fwd.x + d.y * g_fwd.y + d.z * g_fwd.z);
}

/* ------------------------------------------------------------------ */
/* Physics: AABB vs voxel grid, axis-separated                        */
/* ------------------------------------------------------------------ */

#define PLAYER_HALF 0.3f
#define PLAYER_H 1.8f

static int player_collides(const Craft *c) {
    int x0 = (int)floorf(c->px - PLAYER_HALF);
    int x1 = (int)floorf(c->px + PLAYER_HALF - 0.001f);
    int y0 = (int)floorf(c->py);
    int y1 = (int)floorf(c->py + PLAYER_H - 0.001f);
    int z0 = (int)floorf(c->pz - PLAYER_HALF);
    int z1 = (int)floorf(c->pz + PLAYER_HALF - 0.001f);
    int x, y, z;
    for (y = y0; y <= y1; y++)
        for (z = z0; z <= z1; z++)
            for (x = x0; x <= x1; x++)
                if (solid_at(c, x, y, z)) return 1;
    return 0;
}

static void move_axis(Craft *c, int axis, float delta) {
    if (delta == 0.0f) return;
    if (axis == 0) {
        c->px += delta;
        if (player_collides(c)) {
            if (delta > 0.0f) c->px = floorf(c->px + PLAYER_HALF) - PLAYER_HALF - 0.001f;
            else c->px = floorf(c->px - PLAYER_HALF) + 1.0f + PLAYER_HALF + 0.001f;
            c->vx = 0.0f;
        }
    } else if (axis == 1) {
        c->py += delta;
        if (player_collides(c)) {
            if (delta > 0.0f) {
                c->py = floorf(c->py + PLAYER_H) - PLAYER_H - 0.001f;
            } else {
                c->py = floorf(c->py) + 1.0f;
                c->on_ground = 1;
            }
            c->vy = 0.0f;
        }
    } else {
        c->pz += delta;
        if (player_collides(c)) {
            if (delta > 0.0f) c->pz = floorf(c->pz + PLAYER_HALF) - PLAYER_HALF - 0.001f;
            else c->pz = floorf(c->pz - PLAYER_HALF) + 1.0f + PLAYER_HALF + 0.001f;
            c->vz = 0.0f;
        }
    }
}

static void step_physics(Craft *c, float dt, uint32_t keys) {
    float sy = sinf(c->yaw), cy = cosf(c->yaw);
    float fwd_x = -sy, fwd_z = -cy;
    float right_x = cy, right_z = -sy;
    float wx = 0.0f, wz = 0.0f;
    float speed;
    int sub, i, n;

    if (keys & CK_W) { wx += fwd_x; wz += fwd_z; }
    if (keys & CK_S) { wx -= fwd_x; wz -= fwd_z; }
    if (keys & CK_D) { wx += right_x; wz += right_z; }
    if (keys & CK_A) { wx -= right_x; wz -= right_z; }
    {
        float len = sqrtf(wx * wx + wz * wz);
        if (len > 0.001f) { wx /= len; wz /= len; }
    }
    speed = (keys & CK_SHIFT) ? 7.0f : 4.3f;
    c->vx = wx * speed;
    c->vz = wz * speed;

    if ((keys & CK_SPACE) && c->on_ground) {
        c->vy = 8.4f;
        c->on_ground = 0;
    }
    c->vy -= 24.0f * dt;
    if (c->vy < -40.0f) c->vy = -40.0f;

    n = (int)(dt / (1.0f / 120.0f)) + 1;
    if (n > 4) n = 4;
    sub = n;
    for (i = 0; i < sub; i++) {
        float h = dt / (float)sub;
        c->on_ground = 0;
        move_axis(c, 0, c->vx * h);
        move_axis(c, 2, c->vz * h);
        move_axis(c, 1, c->vy * h);
        if (c->vy == 0.0f && (keys & CK_SPACE)) {
            /* grounded this substep; jump handled next frame tick */
            c->on_ground = 1;
        }
    }
    /* Standing still on ground: keep the flag for jump responsiveness. */
    if (player_collides(c)) {
        /* Pushed inside by rounding: nudge up out of the floor. */
        c->py += 0.01f;
    }
}

/* ------------------------------------------------------------------ */
/* Voxel raycast (Amanatides & Woo DDA)                               */
/* ------------------------------------------------------------------ */

static void update_target(Craft *c) {
    float ox = g_eye.x, oy = g_eye.y, oz = g_eye.z;
    float dx = g_fwd.x, dy = g_fwd.y, dz = g_fwd.z;
    int x = (int)floorf(ox), y = (int)floorf(oy), z = (int)floorf(oz);
    int step_x = dx > 0.0f ? 1 : -1;
    int step_y = dy > 0.0f ? 1 : -1;
    int step_z = dz > 0.0f ? 1 : -1;
    float tdx = dx != 0.0f ? fabsf(1.0f / dx) : 1e30f;
    float tdy = dy != 0.0f ? fabsf(1.0f / dy) : 1e30f;
    float tdz = dz != 0.0f ? fabsf(1.0f / dz) : 1e30f;
    float tmx = dx != 0.0f ? ((dx > 0.0f ? (float)(x + 1) - ox : ox - (float)x) * tdx) : 1e30f;
    float tmy = dy != 0.0f ? ((dy > 0.0f ? (float)(y + 1) - oy : oy - (float)y) * tdy) : 1e30f;
    float tmz = dz != 0.0f ? ((dz > 0.0f ? (float)(z + 1) - oz : oz - (float)z) * tdz) : 1e30f;
    float t = 0.0f;
    int nx = 0, ny = 0, nz = 0;
    int iter;

    c->has_target = 0;
    for (iter = 0; iter < 128; iter++) {
        if (tmx <= tmy && tmx <= tmz) {
            x += step_x; t = tmx; tmx += tdx;
            nx = -step_x; ny = 0; nz = 0;
        } else if (tmy <= tmz) {
            y += step_y; t = tmy; tmy += tdy;
            nx = 0; ny = -step_y; nz = 0;
        } else {
            z += step_z; t = tmz; tmz += tdz;
            nx = 0; ny = 0; nz = -step_z;
        }
        if (t > 6.0f) break;
        if (in_world(x, y, z) && craft_block(c, x, y, z) != CB_AIR) {
            c->has_target = 1;
            c->tx = x; c->ty = y; c->tz = z;
            c->nx = nx; c->ny = ny; c->nz = nz;
            break;
        }
    }
}

static void do_actions(Craft *c, uint32_t keys, float dt) {
    int i;
    if (c->action_cd > 0.0f) c->action_cd -= dt;

    /* Hotbar selection on key press edges. */
    for (i = 0; i < 6; i++) {
        uint32_t bit = CK_1 << i;
        if ((keys & bit) && !(c->prev_keys & bit)) c->selected = i;
    }

    if ((keys & CK_BREAK) && c->action_cd <= 0.0f && c->has_target &&
        c->ty > 0) {
        set_block(c, c->tx, c->ty, c->tz, CB_AIR);
        c->action_cd = 0.18f;
        c->action = CBACT_BREAK;
        c->broken++;
        update_target(c);
    } else if ((keys & CK_PLACE) && c->action_cd <= 0.0f && c->has_target) {
        int x = c->tx + c->nx, y = c->ty + c->ny, z = c->tz + c->nz;
        if (in_world(x, y, z) && craft_block(c, x, y, z) == CB_AIR) {
            /* Do not place inside the player AABB. */
            int hit_player =
                (float)x + 1.0f > c->px - PLAYER_HALF && (float)x < c->px + PLAYER_HALF &&
                (float)y + 1.0f > c->py && (float)y < c->py + PLAYER_H &&
                (float)z + 1.0f > c->pz - PLAYER_HALF && (float)z < c->pz + PLAYER_HALF;
            if (!hit_player) {
                set_block(c, x, y, z, g_palette[c->selected]);
                c->action_cd = 0.18f;
                c->action = CBACT_PLACE;
                c->placed++;
                update_target(c);
            }
        }
    }
}

/* ------------------------------------------------------------------ */
/* Face collection (shared by software and GPU renderers)             */
/* ------------------------------------------------------------------ */

#define CRAFT_MAX_FACES 60000

static CSceneFace g_faces[CRAFT_MAX_FACES];
static int g_face_count = 0;

static uint32_t mix_col(uint32_t c1, uint32_t c2, float t) {
    int r1 = (int)((c1 >> 16) & 0xFFu), g1 = (int)((c1 >> 8) & 0xFFu), b1 = (int)(c1 & 0xFFu);
    int r2 = (int)((c2 >> 16) & 0xFFu), g2 = (int)((c2 >> 8) & 0xFFu), b2 = (int)(c2 & 0xFFu);
    t = clampf_(t, 0.0f, 1.0f);
    return pack_col((int)((float)r1 + ((float)r2 - (float)r1) * t),
                    (int)((float)g1 + ((float)g2 - (float)g1) * t),
                    (int)((float)b1 + ((float)b2 - (float)b1) * t));
}

static uint32_t shade_col(uint32_t col, float f) {
    return pack_col((int)((float)((col >> 16) & 0xFFu) * f),
                    (int)((float)((col >> 8) & 0xFFu) * f),
                    (int)((float)(col & 0xFFu) * f));
}

/* Face tables: 0:+X 1:-X 2:+Y 3:-Y 4:+Z 5:-Z */
static const int g_face_dir[6][3] = {
    {1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}
};
static const int g_face_corner[6][4][3] = {
    {{1,0,1},{1,0,0},{1,1,0},{1,1,1}},
    {{0,0,0},{0,0,1},{0,1,1},{0,1,0}},
    {{0,1,1},{1,1,1},{1,1,0},{0,1,0}},
    {{0,0,0},{1,0,0},{1,0,1},{0,0,1}},
    {{1,0,1},{0,0,1},{0,1,1},{1,1,1}},
    {{0,0,0},{1,0,0},{1,1,0},{0,1,0}}
};
static const float g_face_shade[6] = {0.82f, 0.62f, 1.0f, 0.55f, 0.72f, 0.88f};

static uint32_t block_face_color(int id, int face) {
    switch (id) {
    case CB_GRASS:
        if (face == 2) return 0x69B43Cu;
        if (face == 3) return 0x8A6544u;
        return mix_col(0x8A6544u, 0x69B43Cu, 0.28f);
    case CB_DIRT: return 0x8A6544u;
    case CB_STONE: return 0x8D8D8Du;
    case CB_WOOD:
        if (face == 2 || face == 3) return 0xA88A5Bu;
        return 0x6B5133u;
    case CB_PLANKS: return 0xB08D57u;
    case CB_LEAVES: return 0x3E7A26u;
    case CB_SAND: return 0xDBC98Fu;
    default: return 0xFF00FFu;
    }
}

/* Clip camera-space polygon against z >= near (Sutherland-Hodgman). */
static int clip_poly(const Vec3 *in, int n, float near_z, Vec3 *out) {
    Vec3 buf[10];
    int i, m = 0;
    if (n <= 0) return 0;
    memcpy(buf, in, sizeof(Vec3) * (size_t)n);
    /* single plane: walk edges */
    {
        Vec3 cur = buf[n - 1];
        float cur_d = cur.z - near_z;
        int cur_in = cur_d >= 0.0f;
        for (i = 0; i < n; i++) {
            Vec3 nxt = buf[i];
            float nxt_d = nxt.z - near_z;
            int nxt_in = nxt_d >= 0.0f;
            if (nxt_in != cur_in) {
                float t = cur_d / (cur_d - nxt_d);
                Vec3 ip = v3(cur.x + (nxt.x - cur.x) * t,
                             cur.y + (nxt.y - cur.y) * t,
                             cur.z + (nxt.z - cur.z) * t);
                if (m < 10) out[m++] = ip;
            }
            if (nxt_in && m < 10) out[m++] = nxt;
            cur = nxt; cur_d = nxt_d; cur_in = nxt_in;
        }
    }
    return m;
}

static int face_depth_cmp(const void *pa, const void *pb) {
    const CSceneFace *a = (const CSceneFace *)pa;
    const CSceneFace *b = (const CSceneFace *)pb;
    if (a->depth < b->depth) return 1;
    if (a->depth > b->depth) return -1;
    return 0;
}

static void collect_faces(Craft *c) {
    int x, y, z, f;
    g_face_count = 0;
    for (y = 0; y < CB_WORLD_Y; y++) {
        for (z = 0; z < CB_WORLD_Z; z++) {
            for (x = 0; x < CB_WORLD_X; x++) {
                int id = craft_block(c, x, y, z);
                if (id == CB_AIR) continue;
                for (f = 0; f < 6; f++) {
                    int nx = x + g_face_dir[f][0];
                    int ny = y + g_face_dir[f][1];
                    int nz = z + g_face_dir[f][2];
                    Vec3 cam[4], clipped[10];
                    int n, k;
                    float avg_z = 0.0f;
                    uint32_t col;
                    float fog_t, var;
                    unsigned hv;
                    if (craft_block(c, nx, ny, nz) != CB_AIR) continue;
                    for (k = 0; k < 4; k++) {
                        Vec3 w = v3((float)(x + g_face_corner[f][k][0]),
                                    (float)(y + g_face_corner[f][k][1]),
                                    (float)(z + g_face_corner[f][k][2]));
                        cam[k] = world_to_cam(w);
                    }
                    n = clip_poly(cam, 4, 0.25f, clipped);
                    if (n < 3 || n > 6) continue;
                    for (k = 0; k < n; k++) avg_z += clipped[k].z;
                    avg_z /= (float)n;
                    if (avg_z > 110.0f) continue;
                    hv = (unsigned)(x * 374761393 + y * 668265263 + z * 1274126177);
                    hv = (hv ^ (hv >> 13)) % 9u;
                    var = 0.92f + 0.02f * (float)hv;
                    if (id == CB_LEAVES) var = 0.85f + 0.04f * (float)hv;
                    col = shade_col(block_face_color(id, f),
                                    g_face_shade[f] * var);
                    fog_t = clampf_((avg_z - 16.0f) / 60.0f, 0.0f, 0.85f);
                    col = mix_col(col, 0xBCD3E8u, fog_t);
                    {
                        CSceneFace *fc = &g_faces[g_face_count];
                        fc->n = n;
                        fc->col = col;
                        fc->depth = avg_z;
                        for (k = 0; k < n; k++) {
                            fc->v[k].x = clipped[k].x;
                            fc->v[k].y = clipped[k].y;
                            fc->v[k].z = clipped[k].z;
                        }
                        g_face_count++;
                        if (g_face_count >= CRAFT_MAX_FACES) return;
                    }
                }
            }
        }
    }
    qsort(g_faces, (size_t)g_face_count, sizeof(CSceneFace), face_depth_cmp);
}

/* ------------------------------------------------------------------ */
/* Public API: init / frame                                           */
/* ------------------------------------------------------------------ */

void craft_init(Craft *c, uint32_t *fb, int fw, int fh) {
    memset(c, 0, sizeof(*c));
    c->fb = fb;
    c->fw = fw;
    c->fh = fh;
    c->selected = 0;
    gen_world(c);
    compute_basis(c);
    update_target(c);
}

void craft_frame(Craft *c, float dt, uint32_t keys, float mouse_dx, float mouse_dy) {
    if (dt <= 0.0f) dt = 1.0f / 60.0f;
    if (dt > 0.05f) dt = 0.05f;
    c->time += dt;

    c->yaw -= mouse_dx;
    c->pitch = clampf_(c->pitch - mouse_dy, -1.45f, 1.45f);

    compute_basis(c);
    step_physics(c, dt, keys);
    compute_basis(c);
    update_target(c);
    do_actions(c, keys, dt);

    c->prev_keys = keys;
}

int craft_take_action(Craft *c) {
    int a = c->action;
    c->action = CBACT_NONE;
    return a;
}

/* ------------------------------------------------------------------ */
/* Software renderer (headless)                                       */
/* ------------------------------------------------------------------ */

static void put_px(Craft *c, int x, int y, uint32_t col) {
    if (x < 0 || y < 0 || x >= c->fw || y >= c->fh) return;
    c->fb[y * c->fw + x] = 0xFF000000u | col;
}

static void fill_tri(Craft *c, float x0, float y0, float x1, float y1,
                     float x2, float y2, uint32_t col) {
    float minx = x0 < x1 ? (x0 < x2 ? x0 : x2) : (x1 < x2 ? x1 : x2);
    float maxx = x0 > x1 ? (x0 > x2 ? x0 : x2) : (x1 > x2 ? x1 : x2);
    float miny = y0 < y1 ? (y0 < y2 ? y0 : y2) : (y1 < y2 ? y1 : y2);
    float maxy = y0 > y1 ? (y0 > y2 ? y0 : y2) : (y1 > y2 ? y1 : y2);
    float area = (x1 - x0) * (y2 - y0) - (y1 - y0) * (x2 - x0);
    int ix0, ix1, iy0, iy1, px, py;
    if (area == 0.0f) return;
    ix0 = (int)floorf(minx); ix1 = (int)floorf(maxx);
    iy0 = (int)floorf(miny); iy1 = (int)floorf(maxy);
    if (ix0 < 0) ix0 = 0;
    if (iy0 < 0) iy0 = 0;
    if (ix1 > c->fw - 1) ix1 = c->fw - 1;
    if (iy1 > c->fh - 1) iy1 = c->fh - 1;
    for (py = iy0; py <= iy1; py++) {
        float cy = (float)py + 0.5f;
        for (px = ix0; px <= ix1; px++) {
            float cx = (float)px + 0.5f;
            float w0 = (x1 - x0) * (cy - y0) - (y1 - y0) * (cx - x0);
            float w1 = (x2 - x1) * (cy - y1) - (y2 - y1) * (cx - x1);
            float w2 = (x0 - x2) * (cy - y2) - (y0 - y2) * (cx - x2);
            if (area > 0.0f) {
                if (w0 >= 0.0f && w1 >= 0.0f && w2 >= 0.0f) put_px(c, px, py, col);
            } else {
                if (w0 <= 0.0f && w1 <= 0.0f && w2 <= 0.0f) put_px(c, px, py, col);
            }
        }
    }
}

static void draw_line(Craft *c, int x0, int y0, int x1, int y1, uint32_t col) {
    int dx = abs(x1 - x0), dy = -abs(y1 - y0);
    int sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1;
    int err = dx + dy;
    for (;;) {
        put_px(c, x0, y0, col);
        if (x0 == x1 && y0 == y1) break;
        {
            int e2 = 2 * err;
            if (e2 >= dy) { err += dy; x0 += sx; }
            if (e2 <= dx) { err += dx; y0 += sy; }
        }
    }
}

static void project_pt(Craft *c, Vec3 cam, float *sx, float *sy) {
    if (cam.z < 0.001f) cam.z = 0.001f;
    *sx = (float)c->fw * 0.5f + g_focal * cam.x / cam.z;
    *sy = (float)c->fh * 0.5f - g_focal * cam.y / cam.z;
}

void craft_render(Craft *c) {
    int i, y;
    float horizon_y;
    if (!c->fb || c->fw <= 0 || c->fh <= 0) return;
    craft_gpu_prepare(c);

    /* Sky gradient. */
    horizon_y = (float)c->fh * 0.5f +
                g_focal * (sinf(c->pitch) / fmaxf(cosf(c->pitch), 0.001f));
    for (y = 0; y < c->fh; y++) {
        float t = horizon_y > 1.0f ? (float)y / horizon_y : 1.0f;
        uint32_t col = mix_col(0x4A82C8u, 0xBCD3E8u, t);
        int x;
        for (x = 0; x < c->fw; x++) put_px(c, x, y, col);
    }

    /* Faces, far -> near. */
    for (i = 0; i < g_face_count; i++) {
        CSceneFace *f = &g_faces[i];
        float sx[6], sy[6];
        int k;
        for (k = 0; k < f->n; k++)
            project_pt(c, v3(f->v[k].x, f->v[k].y, f->v[k].z), &sx[k], &sy[k]);
        for (k = 1; k + 1 < f->n; k++)
            fill_tri(c, sx[0], sy[0], sx[k], sy[k], sx[k + 1], sy[k + 1], f->col);
    }

    /* Target block wireframe highlight. */
    if (c->has_target) {
        static const int edges[12][2] = {
            {0,1},{1,3},{3,2},{2,0},{4,5},{5,7},{7,6},{6,4},
            {0,4},{1,5},{2,6},{3,7}
        };
        float cx = (float)c->tx, cy = (float)c->ty, cz = (float)c->tz;
        float sx[8], sy[8];
        int ok = 1, e, k;
        for (k = 0; k < 8; k++) {
            Vec3 w = v3(cx + (float)(k & 1) * 1.002f - 0.001f,
                        cy + (float)((k >> 1) & 1) * 1.002f - 0.001f,
                        cz + (float)((k >> 2) & 1) * 1.002f - 0.001f);
            Vec3 cm = world_to_cam(w);
            if (cm.z < 0.3f) { ok = 0; break; }
            project_pt(c, cm, &sx[k], &sy[k]);
        }
        if (ok) {
            for (e = 0; e < 12; e++) {
                int a = edges[e][0], b = edges[e][1];
                draw_line(c, (int)sx[a] + 1, (int)sy[a] + 1,
                          (int)sx[b] + 1, (int)sy[b] + 1, 0x10131Cu);
                draw_line(c, (int)sx[a], (int)sy[a], (int)sx[b], (int)sy[b], 0xFFFFFFu);
            }
        }
    }
}

/* ------------------------------------------------------------------ */
/* GPU accessors                                                      */
/* ------------------------------------------------------------------ */

void craft_gpu_prepare(Craft *c) {
    compute_basis(c);
    collect_faces(c);
}

const CSceneFace *craft_gpu_faces(Craft *c, int *count_out) {
    (void)c;
    if (count_out) *count_out = g_face_count;
    return g_faces;
}

float craft_gpu_focal(Craft *c) {
    (void)c;
    return g_focal;
}

void craft_gpu_project(Craft *c, float cx, float cy, float cz, float *sx, float *sy) {
    if (cz < 0.001f) cz = 0.001f;
    *sx = (float)c->fw * 0.5f + g_focal * cx / cz;
    *sy = (float)c->fh * 0.5f - g_focal * cy / cz;
}

void craft_gpu_sky(Craft *c, float *horizon_y, uint32_t *top, uint32_t *horizon) {
    if (horizon_y)
        *horizon_y = (float)c->fh * 0.5f +
                     g_focal * (sinf(c->pitch) / fmaxf(cosf(c->pitch), 0.001f));
    if (top) *top = 0x4A82C8u;
    if (horizon) *horizon = 0xBCD3E8u;
}

int craft_gpu_target(Craft *c, int *x, int *y, int *z) {
    if (!c->has_target) return 0;
    *x = c->tx; *y = c->ty; *z = c->tz;
    return 1;
}

/* ------------------------------------------------------------------ */
/* HUD overlay (straight alpha)                                       */
/* ------------------------------------------------------------------ */

static void fmt_int(char *buf, int *len, int v) {
    char tmp[16];
    int n = 0, neg = 0;
    if (v < 0) { neg = 1; v = -v; }
    if (v == 0) tmp[n++] = '0';
    while (v > 0) { tmp[n++] = (char)('0' + v % 10); v /= 10; }
    if (neg) buf[(*len)++] = '-';
    while (n > 0) buf[(*len)++] = tmp[--n];
    buf[*len] = 0;
}

static void append_str(char *buf, int *len, const char *s) {
    while (*s) buf[(*len)++] = *s++;
    buf[*len] = 0;
}

void craft_render_overlay(Craft *c, uint32_t *fb) {
    uint32_t *save = c->fb;
    int i, n = c->fw * c->fh;
    int slot_w = 46, gap = 6, total, x0, i2;
    char buf[128];
    int len;
    if (!fb || c->fw <= 0 || c->fh <= 0) return;
    for (i = 0; i < n; i++) fb[i] = 0;
    g_alpha_mode = 1;
    c->fb = fb;

    /* Crosshair. */
    blend_rect(c, c->fw / 2 - 8, c->fh / 2 - 1, 17, 3, 0x10131C, 0.85f);
    blend_rect(c, c->fw / 2 - 1, c->fh / 2 - 8, 3, 17, 0x10131C, 0.85f);
    blend_rect(c, c->fw / 2 - 7, c->fh / 2 - 1, 15, 1, 0xFFFFFF, 0.95f);
    blend_rect(c, c->fw / 2 - 1, c->fh / 2 - 7, 1, 15, 0xFFFFFF, 0.95f);

    /* Info panel. */
    blend_rect(c, 12, 12, 340, 118, 0x0E1626, 0.72f);
    rect_outline(c, 12, 12, 340, 118, 0x5E7CA6, 2);
    draw_text_shadow(c, 22, 22, 2, "МИНИ-КРАФТ", 0xFFFFFF);
    len = 0;
    append_str(buf, &len, "ПОЗИЦИЯ ");
    fmt_int(buf, &len, (int)floorf(c->px));
    append_str(buf, &len, ", ");
    fmt_int(buf, &len, (int)floorf(c->py));
    append_str(buf, &len, ", ");
    fmt_int(buf, &len, (int)floorf(c->pz));
    draw_text_shadow(c, 22, 54, 1, buf, 0xCFE3FF);
    draw_text_shadow(c, 22, 72, 1, "WASD — ДВИЖЕНИЕ, ПРОБЕЛ — ПРЫЖОК", 0xCFE3FF);
    draw_text_shadow(c, 22, 90, 1, "ЛКМ — СЛОМАТЬ, ПКМ — ПОСТАВИТЬ", 0xCFE3FF);
    draw_text_shadow(c, 22, 108, 1, "1-6 — ВЫБОР БЛОКА, SHIFT — БЕГ", 0x9FB4D8);

    /* Hotbar. */
    total = 6 * slot_w + 5 * gap;
    x0 = (c->fw - total) / 2;
    for (i2 = 0; i2 < 6; i2++) {
        int bx = x0 + i2 * (slot_w + gap);
        int by = c->fh - 12 - slot_w;
        int id = g_palette[i2];
        uint32_t col = block_face_color(id, 0);
        if (id == CB_GRASS) col = block_face_color(id, 2);
        blend_rect(c, bx, by, slot_w, slot_w, 0x0E1626, 0.72f);
        blend_rect(c, bx + 4, by + 4, slot_w - 8, slot_w - 8, col, 0.95f);
        if (i2 == c->selected)
            rect_outline(c, bx, by, slot_w, slot_w, 0xFFFFFF, 3);
        else
            rect_outline(c, bx, by, slot_w, slot_w, 0x3A4A66, 2);
    }
    draw_text_center(c, c->fh - 12 - slot_w - 26, 1,
                     craft_block_name(g_palette[c->selected]), 0xFFFFFF);

    g_alpha_mode = 0;
    c->fb = save;
}
