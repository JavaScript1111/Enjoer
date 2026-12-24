/*
 * Cube Arena core: simulation + software 3D renderer.
 * Copyright (C) 2026 Dmitry Gustenev (Dimasi4ek229). All rights reserved.
 * Written from scratch for this project; see arena.h.
 */
#include "arena.h"
#include "font_outlines.h"

/* ------------------------------------------------------------------ */
/* Small math helpers (core avoids libm so it also builds freestanding) */
/* ------------------------------------------------------------------ */

#define A_PI     3.14159265f
#define A_TWO_PI 6.28318531f

static float clampf(float x, float lo, float hi) {
    if (x < lo) return lo;
    if (x > hi) return hi;
    return x;
}
static float maxf(float a, float b) { return a > b ? a : b; }
static float minf(float a, float b) { return a < b ? b : a; }
static float absf(float x) { return x < 0.0f ? -x : x; }

static float floorf_(float x) {
    int i = (int)x;
    if ((float)i > x) return (float)(i - 1);
    return (float)i;
}
static float sqrtf_(float x) {
    /* Fast inverse-sqrt approximation + Newton steps (plenty for a game,
     * and keeps the core free of libm on every target). */
    union { float f; uint32_t i; } v;
    float g;
    int i;
    if (x <= 0.0f) return 0.0f;
    v.f = x;
    v.i = 0x5f3759dfu - (v.i >> 1);
    g = v.f;
    for (i = 0; i < 4; i++) g = g * (1.5f - 0.5f * x * g * g);
    return x * g;
}
static float sinf_(float x) {
    float x2, r;
    x = x - A_TWO_PI * floorf_(x / A_TWO_PI);
    if (x > A_PI) x -= A_TWO_PI;
    x2 = x * x;
    r = -2.5052108e-08f;
    r = r * x2 + 2.7557319e-06f;
    r = r * x2 - 0.0001984127f;
    r = r * x2 + 0.008333333f;
    r = r * x2 - 0.16666667f;
    r = r * x2 + 1.0f;
    return x * r;
}
static float cosf_(float x) { return sinf_(x + A_PI * 0.5f); }

static float atanf_(float x) {
    int i;
    float x2, r;
    for (i = 0; i < 4; i++) x = x / (1.0f + sqrtf_(1.0f + x * x));
    x2 = x * x;
    r = 1.0f / 13.0f;    r = r * x2 - 1.0f / 11.0f;
    r = r * x2 + 1.0f / 9.0f;  r = r * x2 - 1.0f / 7.0f;
    r = r * x2 + 1.0f / 5.0f;  r = r * x2 - 1.0f / 3.0f;
    r = r * x2 + 1.0f;
    return 16.0f * x * r;
}
static float atan2f_(float y, float x) {
    if (x > 0.0f) return atanf_(y / x);
    if (x < 0.0f) return y >= 0.0f ? atanf_(y / x) + A_PI : atanf_(y / x) - A_PI;
    if (y > 0.0f) return A_PI * 0.5f;
    if (y < 0.0f) return -A_PI * 0.5f;
    return 0.0f;
}
static float norm_angle(float x) {
    while (x > A_PI) x -= A_TWO_PI;
    while (x < -A_PI) x += A_TWO_PI;
    return x;
}

static uint32_t rng_next(Arena *a) {
    uint32_t s = a->rng;
    if (s == 0) s = 2463534242u;
    s ^= s << 13; s ^= s >> 17; s ^= s << 5;
    a->rng = s;
    return s;
}
static float rng_float(Arena *a) {
    return (float)(rng_next(a) >> 8) * (1.0f / 16777216.0f);
}
static float rng_range(Arena *a, float lo, float hi) {
    return lo + (hi - lo) * rng_float(a);
}

/* ------------------------------------------------------------------ */
/* Colours (0xRRGGBB internally, 0xAARRGGBB in the framebuffer)       */
/* ------------------------------------------------------------------ */

static int chan_r(uint32_t c) { return (int)((c >> 16) & 0xFFu); }
static int chan_g(uint32_t c) { return (int)((c >> 8) & 0xFFu); }
static int chan_b(uint32_t c) { return (int)(c & 0xFFu); }
static uint32_t pack_col(int r, int g, int b) {
    r = (int)clampf((float)r, 0.0f, 255.0f);
    g = (int)clampf((float)g, 0.0f, 255.0f);
    b = (int)clampf((float)b, 0.0f, 255.0f);
    return ((uint32_t)r << 16) | ((uint32_t)g << 8) | (uint32_t)b;
}
static uint32_t mix_col(uint32_t c1, uint32_t c2, float t) {
    t = clampf(t, 0.0f, 1.0f);
    return pack_col(
        (int)((float)chan_r(c1) + ((float)chan_r(c2) - (float)chan_r(c1)) * t),
        (int)((float)chan_g(c1) + ((float)chan_g(c2) - (float)chan_g(c1)) * t),
        (int)((float)chan_b(c1) + ((float)chan_b(c2) - (float)chan_b(c1)) * t));
}
static uint32_t scale_col(uint32_t c, float f) {
    return pack_col((int)((float)chan_r(c) * f),
                    (int)((float)chan_g(c) * f),
                    (int)((float)chan_b(c) * f));
}

static const uint32_t BOT_COLS[6] = {
    0xE0574B, 0x4D8DE4, 0x43B581, 0xE8A13C, 0x9B6DE0, 0x3FC1C9
};

/* ------------------------------------------------------------------ */
/* Framebuffer / HUD drawing primitives                               */
/* ------------------------------------------------------------------ */

static void put_px(Arena *a, int x, int y, uint32_t col) {
    if (x >= 0 && y >= 0 && x < a->fw && y < a->fh)
        a->fb[y * a->fw + x] = 0xFF000000u | col;
}
static int g_alpha_mode = 0; /* straight-alpha compositing (HUD overlay) */

static void blend_px(Arena *a, int x, int y, uint32_t col, float alpha) {
    uint32_t cur, mixed;
    if (x < 0 || y < 0 || x >= a->fw || y >= a->fh) return;
    if (alpha <= 0.0f) return;
    if (g_alpha_mode) {
        float da, sa, oa, ia;
        cur = a->fb[y * a->fw + x];
        da = (float)((cur >> 24) & 0xFFu) * (1.0f / 255.0f);
        sa = clampf(alpha, 0.0f, 1.0f);
        oa = sa + da * (1.0f - sa);
        ia = da * (1.0f - sa);
        if (oa <= 0.001f) { a->fb[y * a->fw + x] = 0; return; }
        mixed = pack_col(
            (int)(((float)chan_r(col) * sa + (float)chan_r(cur) * ia) / oa),
            (int)(((float)chan_g(col) * sa + (float)chan_g(cur) * ia) / oa),
            (int)(((float)chan_b(col) * sa + (float)chan_b(cur) * ia) / oa));
        a->fb[y * a->fw + x] = ((uint32_t)(int)(oa * 255.0f + 0.5f) << 24) | mixed;
        return;
    }
    if (alpha >= 1.0f) { put_px(a, x, y, col); return; }
    cur = a->fb[y * a->fw + x] & 0xFFFFFFu;
    mixed = mix_col(cur, col, alpha);
    a->fb[y * a->fw + x] = 0xFF000000u | mixed;
}
static void fill_rect(Arena *a, int x0, int y0, int x1, int y1, uint32_t col) {
    int x, y;
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > a->fw) x1 = a->fw;
    if (y1 > a->fh) y1 = a->fh;
    for (y = y0; y < y1; y++) {
        uint32_t *row = &a->fb[y * a->fw];
        for (x = x0; x < x1; x++) row[x] = 0xFF000000u | col;
    }
}
static void blend_rect(Arena *a, int x0, int y0, int x1, int y1, uint32_t col, float alpha) {
    int x, y;
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > a->fw) x1 = a->fw;
    if (y1 > a->fh) y1 = a->fh;
    for (y = y0; y < y1; y++)
        for (x = x0; x < x1; x++) blend_px(a, x, y, col, alpha);
}
static void rect_outline(Arena *a, int x0, int y0, int x1, int y1, uint32_t col, int th) {
    fill_rect(a, x0, y0, x1, y0 + th, col);
    fill_rect(a, x0, y1 - th, x1, y1, col);
    fill_rect(a, x0, y0, x0 + th, y1, col);
    fill_rect(a, x1 - th, y0, x1, y1, col);
}
static void draw_line(Arena *a, int x0, int y0, int x1, int y1, uint32_t col) {
    int dx = x1 - x0, dy = y1 - y0;
    int steps = (absf((float)dx) > absf((float)dy) ? (int)absf((float)dx) : (int)absf((float)dy));
    int i;
    if (steps < 1) steps = 1;
    for (i = 0; i <= steps; i++) {
        float t = (float)i / (float)steps;
        put_px(a, (int)((float)x0 + (float)dx * t), (int)((float)y0 + (float)dy * t), col);
    }
}
static void fill_circle_blend(Arena *a, int cx, int cy, int r, uint32_t col, float alpha) {
    int x, y;
    for (y = cy - r; y <= cy + r; y++)
        for (x = cx - r; x <= cx + r; x++) {
            int dx = x - cx, dy = y - cy;
            if (dx * dx + dy * dy <= r * r) blend_px(a, x, y, col, alpha);
        }
}

/* --- Outline font: ComicRelief glyphs baked to font_outlines.h --- */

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

static void raster_glyph(Arena *a, const CAFontGlyph *g, float origin_x,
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
    x0 = (int)floorf_(g_glyph_px[0][0]);
    x1 = x0;
    y0 = (int)floorf_(g_glyph_px[0][1]);
    y1 = y0;
    for (i = 1; i < g->npts; i++) {
        int px = (int)floorf_(g_glyph_px[i][0]);
        int py = (int)floorf_(g_glyph_px[i][1]);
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
                        int px0 = (int)floorf_(prev_x);
                        int px1 = (int)floorf_(cx);
                        int q;
                        if (px0 < x0) px0 = x0;
                        if (px1 >= x1) px1 = x1 - 1;
                        for (q = px0; q <= px1; q++) {
                            float cov = minf(cx, (float)(q + 1)) - maxf(prev_x, (float)q);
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

static void draw_text(Arena *a, int x, int y, int scale, const char *s, uint32_t col) {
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

static void draw_text_shadow(Arena *a, int x, int y, int scale, const char *s, uint32_t col) {
    draw_text(a, x + scale, y + scale, scale, s, 0x10131C);
    draw_text(a, x, y, scale, s, col);
}
static void draw_text_center(Arena *a, int y, int scale, const char *s, uint32_t col) {
    draw_text_shadow(a, a->fw / 2 - text_width(s, scale) / 2, y, scale, s, col);
}
static void fmt_int(char *buf, int v) {
    char tmp[12];
    int n = 0, i = 0, neg = 0;
    if (v == 0) { buf[0] = '0'; buf[1] = 0; return; }
    if (v < 0) { neg = 1; v = -v; }
    while (v > 0 && n < 11) { tmp[n++] = (char)('0' + (v % 10)); v /= 10; }
    if (neg) buf[i++] = '-';
    while (n > 0) buf[i++] = tmp[--n];
    buf[i] = 0;
}
static void copy_str(char *dst, const char *src) {
    int i = 0;
    while (src[i]) { dst[i] = src[i]; i++; }
    dst[i] = 0;
}
static void append_str(char *dst, const char *src) {
    int d = 0, s = 0;
    while (dst[d]) d++;
    while (src[s]) dst[d++] = src[s++];
    dst[d] = 0;
}

/* ------------------------------------------------------------------ */
/* World setup                                                        */
/* ------------------------------------------------------------------ */

static void add_world_box(Arena *a, float x, float z, float w, float d,
                          float h, float y0, uint32_t col, int solid) {
    ABox *b;
    if (a->box_count >= ARENA_MAX_BOXES) return;
    b = &a->boxes[a->box_count++];
    b->x = x; b->z = z; b->w = w; b->d = d; b->h = h; b->y0 = y0;
    b->col = col; b->solid = solid;
}

static void setup_world(Arena *a) {
    a->box_count = 0;
    /* Perimeter walls with a lighter top trim. */
    add_world_box(a, 0.0f, -20.5f, 43.0f, 1.0f, 4.5f, 0.0f, 0x7787A3, 1);
    add_world_box(a, 0.0f,  20.5f, 43.0f, 1.0f, 4.5f, 0.0f, 0x7787A3, 1);
    add_world_box(a, -20.5f, 0.0f, 1.0f, 43.0f, 4.5f, 0.0f, 0x6B7B96, 1);
    add_world_box(a,  20.5f, 0.0f, 1.0f, 43.0f, 4.5f, 0.0f, 0x6B7B96, 1);
    add_world_box(a, 0.0f, -20.5f, 43.4f, 1.4f, 0.35f, 4.5f, 0xA7B5CC, 0);
    add_world_box(a, 0.0f,  20.5f, 43.4f, 1.4f, 0.35f, 4.5f, 0xA7B5CC, 0);
    add_world_box(a, -20.5f, 0.0f, 1.4f, 43.4f, 0.35f, 4.5f, 0xA7B5CC, 0);
    add_world_box(a,  20.5f, 0.0f, 1.4f, 43.4f, 0.35f, 4.5f, 0xA7B5CC, 0);
    /* Wooden crates. */
    add_world_box(a,   0.0f, -12.0f, 5.0f, 2.0f, 3.0f, 0.0f, 0xB07D4F, 1);
    add_world_box(a,  -9.0f,  -7.0f, 3.0f, 3.0f, 2.0f, 0.0f, 0xA8743F, 1);
    add_world_box(a,   9.0f,  -7.0f, 3.0f, 3.0f, 2.5f, 0.0f, 0xB98854, 1);
    add_world_box(a, -13.0f,   4.0f, 2.0f, 5.0f, 2.0f, 0.0f, 0xAD7A45, 1);
    add_world_box(a,  13.0f,   4.0f, 2.0f, 5.0f, 2.0f, 0.0f, 0xA8743F, 1);
    add_world_box(a,  -5.0f,   3.0f, 2.0f, 2.0f, 1.5f, 0.0f, 0xC08B57, 1);
    add_world_box(a,   5.0f,   3.0f, 2.0f, 2.0f, 1.5f, 0.0f, 0xB07D4F, 1);
    add_world_box(a,   3.5f,   9.0f, 4.0f, 2.0f, 2.0f, 0.0f, 0xA8743F, 1);
    add_world_box(a, -11.0f,  13.0f, 3.0f, 3.0f, 3.0f, 0.0f, 0xB98854, 1);
    add_world_box(a,  11.0f,  13.0f, 3.0f, 3.0f, 3.0f, 0.0f, 0xAD7A45, 1);
    add_world_box(a, -16.0f, -14.0f, 3.0f, 3.0f, 2.0f, 0.0f, 0xB07D4F, 1);
    add_world_box(a,  16.0f, -14.0f, 3.0f, 3.0f, 2.0f, 0.0f, 0xC08B57, 1);
    add_world_box(a,  16.0f,  16.0f, 3.0f, 3.0f, 2.0f, 0.0f, 0xA8743F, 1);
    add_world_box(a, -16.0f,  16.0f, 3.0f, 3.0f, 2.0f, 0.0f, 0xB98854, 1);
    /* Stone pillars. */
    add_world_box(a,   0.0f,  -3.0f, 1.6f, 1.6f, 4.0f, 0.0f, 0x9AA5B1, 1);
    add_world_box(a, -16.0f,   0.0f, 1.6f, 1.6f, 3.2f, 0.0f, 0x8D99A8, 1);
    add_world_box(a,  16.0f,   0.0f, 1.6f, 1.6f, 3.2f, 0.0f, 0x9AA5B1, 1);

    a->clouds[0].x = -15.0f; a->clouds[0].z = -10.0f;
    a->clouds[1].x =  10.0f; a->clouds[1].z = -18.0f;
    a->clouds[2].x =   0.0f; a->clouds[2].z =   8.0f;
    a->clouds[3].x =  -8.0f; a->clouds[3].z =  14.0f;
    a->clouds[4].x =  18.0f; a->clouds[4].z =   2.0f;
    a->clouds[5].x = -20.0f; a->clouds[5].z =   4.0f;
}

static int wave_bot_count(int wave) {
    int n = 2 + wave;
    return n > 12 ? 12 : n;
}

/* ------------------------------------------------------------------ */
/* Particles                                                          */
/* ------------------------------------------------------------------ */

static void burst(Arena *a, float x, float y, float z, uint32_t col, int count, float speed) {
    int i;
    for (i = 0; i < count; i++) {
        AParticle *p = &a->parts[a->part_cursor];
        float th = rng_range(a, 0.0f, A_TWO_PI);
        float ph = rng_range(a, -0.4f, 1.2f);
        float sp = speed * rng_range(a, 0.4f, 1.1f);
        a->part_cursor = (a->part_cursor + 1) % ARENA_MAX_PARTS;
        p->x = x; p->y = y; p->z = z;
        p->vx = cosf_(th) * sp;
        p->vz = sinf_(th) * sp;
        p->vy = ph * sp + 1.5f;
        p->life = p->maxlife = rng_range(a, 0.35f, 0.8f);
        p->col = col;
        p->size = rng_range(a, 0.05f, 0.11f);
    }
}

/* ------------------------------------------------------------------ */
/* Collision: circle vs axis-aligned boxes, push-out resolution       */
/* ------------------------------------------------------------------ */

static void collide_entity(Arena *a, float *px, float *pz, float r) {
    int i;
    for (i = 0; i < a->box_count; i++) {
        const ABox *b = &a->boxes[i];
        float hw, hd, dx, dz, pen_x, pen_z;
        if (!b->solid) continue;
        hw = b->w * 0.5f + r;
        hd = b->d * 0.5f + r;
        dx = *px - b->x;
        dz = *pz - b->z;
        if (absf(dx) >= hw || absf(dz) >= hd) continue;
        pen_x = hw - absf(dx);
        pen_z = hd - absf(dz);
        if (pen_x < pen_z) *px = b->x + (dx >= 0.0f ? hw : -hw);
        else               *pz = b->z + (dz >= 0.0f ? hd : -hd);
    }
    *px = clampf(*px, -19.4f, 19.4f);
    *pz = clampf(*pz, -19.4f, 19.4f);
}

/* ------------------------------------------------------------------ */
/* Spawning and damage                                                */
/* ------------------------------------------------------------------ */

static int count_bots(const Arena *a) {
    int i, n = 0;
    for (i = 0; i < ARENA_MAX_BOTS; i++)
        if (a->bots[i].active) n++;
    return n;
}

static void spawn_bot(Arena *a) {
    static const float pts[8][2] = {
        { -17.0f, -17.0f }, { 17.0f, -17.0f }, { -17.0f, 17.0f }, { 17.0f, 17.0f },
        { 0.0f, -17.0f }, { -17.0f, 0.0f }, { 17.0f, 0.0f }, { 0.0f, 17.0f }
    };
    int i, best = 0;
    float best_d = -1.0f;
    ABot *bot = NULL;
    for (i = 0; i < ARENA_MAX_BOTS; i++)
        if (!a->bots[i].active) { bot = &a->bots[i]; break; }
    if (!bot) return;
    for (i = 0; i < 8; i++) {
        float dx = pts[i][0] - a->px, dz = pts[i][1] - a->pz;
        float d = dx * dx + dz * dz + rng_float(a) * 30.0f;
        if (d > best_d) { best_d = d; best = i; }
    }
    bot->active = 1;
    bot->x = pts[best][0];
    bot->z = pts[best][1];
    bot->yaw = atan2f_(-(a->px - bot->x), -(a->pz - bot->z));
    bot->maxhp = bot->hp = (float)(50 + a->wave * 10);
    bot->speed = minf(2.3f + (float)a->wave * 0.18f, 4.0f);
    bot->atk_cd = rng_range(a, 0.4f, 1.0f);
    bot->flash = 0.0f; bot->lunge = 0.0f;
    bot->kvx = 0.0f; bot->kvz = 0.0f;
    bot->phase = rng_range(a, 0.0f, A_TWO_PI);
    bot->colidx = (int)(rng_float(a) * 5.99f);
    burst(a, bot->x, 1.0f, bot->z, 0xFFFFFF, 10, 2.5f);
}

static void drop_pickup(Arena *a, float x, float z, int type) {
    int i;
    for (i = 0; i < ARENA_MAX_PICKUPS; i++) {
        if (!a->pickups[i].active) {
            a->pickups[i].active = 1;
            a->pickups[i].type = type;
            a->pickups[i].x = clampf(x, -18.0f, 18.0f);
            a->pickups[i].z = clampf(z, -18.0f, 18.0f);
            a->pickups[i].phase = rng_range(a, 0.0f, A_TWO_PI);
            return;
        }
    }
}

static void damage_player(Arena *a, float amount, float from_x, float from_z) {
    float dx, dz, len;
    if (a->state != AST_PLAY) return;
    a->hp -= amount;
    a->hurt_t = 1.0f;
    a->last_hurt_ago = 0.0f;
    a->sfx = ASFX_HURT;
    dx = a->px - from_x; dz = a->pz - from_z;
    len = sqrtf_(dx * dx + dz * dz);
    if (len > 0.001f) {
        a->px += dx / len * 0.3f;
        a->pz += dz / len * 0.3f;
        collide_entity(a, &a->px, &a->pz, 0.45f);
    }
    if (a->hp <= 0.0f) {
        a->hp = 0.0f;
        a->state = AST_DEAD;
        a->banner = 3; a->banner_t = 1.0f;
        a->sfx = ASFX_DEATH;
        burst(a, a->px, 1.2f, a->pz, 0xE0574B, 24, 4.0f);
    }
}

static void damage_bot(Arena *a, ABot *bot, float amount, float kx, float kz) {
    bot->hp -= amount;
    bot->flash = 0.18f;
    bot->kvx += kx; bot->kvz += kz;
    a->hitmarker_t = 0.25f;
    burst(a, bot->x, 1.2f, bot->z, BOT_COLS[bot->colidx], 8, 3.5f);
    if (bot->hp <= 0.0f) {
        float bx = bot->x, bz = bot->z;
        int ci = bot->colidx;
        bot->active = 0;
        a->kills++;
        a->score += 100 + a->wave * 10;
        a->sfx = ASFX_KILL;
        burst(a, bx, 1.0f, bz, BOT_COLS[ci], 26, 5.0f);
        burst(a, bx, 1.0f, bz, 0xFFFFFF, 10, 3.0f);
        if (rng_float(a) < 0.45f)
            drop_pickup(a, bx, bz, rng_float(a) < 0.55f ? 0 : 1);
    } else {
        a->sfx = ASFX_HIT;
    }
}

/* ------------------------------------------------------------------ */
/* Simulation                                                         */
/* ------------------------------------------------------------------ */

void arena_reset_run(Arena *a) {
    int i;
    for (i = 0; i < ARENA_MAX_BOTS; i++) a->bots[i].active = 0;
    for (i = 0; i < ARENA_MAX_PARTS; i++) a->parts[i].life = 0.0f;
    for (i = 0; i < ARENA_MAX_PICKUPS; i++) a->pickups[i].active = 0;
    a->px = 0.0f; a->pz = 16.0f;
    a->yaw = 0.0f; a->pitch = 0.0f;
    a->eye_y = 1.62f;
    a->hp = a->maxhp = 100.0f;
    a->atk_cd = 0.0f; a->punch_t = 0.0f;
    a->bob_phase = 0.0f; a->bob_amt = 0.0f;
    a->hurt_t = 0.0f; a->hitmarker_t = 0.0f; a->last_hurt_ago = 99.0f;
    a->boost_t = 0.0f;
    a->score = 0; a->wave = 1; a->kills = 0;
    a->spawn_queue = wave_bot_count(1);
    a->spawn_t = 0.6f;
    a->intermission_on = 0; a->intermission_t = 0.0f;
    a->banner = 1; a->banner_t = 2.2f;
    a->message = 0; a->message_t = 0.0f;
    a->sfx = ASFX_WAVE_START;
    a->state = AST_PLAY;
    drop_pickup(a, -8.0f, 10.0f, 0); /* first medkit near the start */
}

void arena_init(Arena *a, uint32_t *fb, int fw, int fh) {
    unsigned char *p = (unsigned char *)a;
    size_t i;
    for (i = 0; i < sizeof(Arena); i++) p[i] = 0;
    a->fb = fb;
    a->fw = fw;
    a->fh = fh;
    a->rng = 2463534242u;
    setup_world(a);
    arena_reset_run(a);
}

static void player_attack(Arena *a) {
    float fx = -sinf_(a->yaw), fz = -cosf_(a->yaw);
    ABot *best = NULL;
    float best_score = 0.0f;
    int i;
    a->atk_cd = 0.38f;
    a->punch_t = 0.22f;
    a->sfx = ASFX_SWING;
    for (i = 0; i < ARENA_MAX_BOTS; i++) {
        ABot *b = &a->bots[i];
        float dx, dz, dist, dot;
        if (!b->active) continue;
        dx = b->x - a->px; dz = b->z - a->pz;
        dist = sqrtf_(dx * dx + dz * dz);
        if (dist > 3.1f || dist < 0.001f) continue;
        dot = (dx * fx + dz * fz) / dist;
        if (dot < 0.45f) continue;
        if (!best || dist - dot * 2.0f < best_score) {
            best = b; best_score = dist - dot * 2.0f;
        }
    }
    if (best) damage_bot(a, best, 20.0f, fx * 6.0f, fz * 6.0f);
}

static void update_bot(Arena *a, ABot *b, float dt) {
    float dx = a->px - b->x, dz = a->pz - b->z;
    float dist = sqrtf_(dx * dx + dz * dz);
    float mx = 0.0f, mz = 0.0f;
    float target_yaw;

    if (b->flash > 0.0f) b->flash -= dt;
    if (b->lunge > 0.0f) b->lunge -= dt;
    if (b->atk_cd > 0.0f) b->atk_cd -= dt;

    if (dist > 0.001f) {
        float nx = dx / dist, nz = dz / dist;
        if (dist > 2.0f) {
            mx = nx; mz = nz;
        } else {
            float orbit = sinf_(a->time * 1.4f + b->phase) * 0.7f;
            mx = -nz * orbit + nx * 0.15f;
            mz = nx * orbit + nz * 0.15f;
            if (dist < 1.25f) { mx -= nx * 0.6f; mz -= nz * 0.6f; }
        }
    }
    b->x += mx * b->speed * dt + b->kvx * dt;
    b->z += mz * b->speed * dt + b->kvz * dt;
    b->kvx *= (1.0f - 6.0f * dt);
    b->kvz *= (1.0f - 6.0f * dt);
    collide_entity(a, &b->x, &b->z, 0.55f);

    target_yaw = atan2f_(-dx, -dz);
    b->yaw += norm_angle(target_yaw - b->yaw) * minf(1.0f, dt * 6.0f);

    if (dist < 2.3f && b->atk_cd <= 0.0f && a->state == AST_PLAY) {
        int dmg = 6 + a->wave;
        if (dmg > 13) dmg = 13;
        b->atk_cd = 1.0f - minf((float)a->wave * 0.03f, 0.25f);
        b->lunge = 0.25f;
        damage_player(a, (float)dmg, b->x, b->z);
    }
}

void arena_frame(Arena *a, float dt, uint32_t keys, float mouse_dx, float mouse_dy) {
    uint32_t pressed;
    int i, j, alive;

    if (!a->fb) return;
    dt = clampf(dt, 0.0f, 0.05f);

    pressed = keys & ~a->prev_keys;
    if ((pressed & AK_R) || (a->state == AST_DEAD && (pressed & AK_ENTER))) {
        arena_reset_run(a);
        a->prev_keys = keys;
        return;
    }
    if (pressed & (AK_P | AK_ESC)) {
        if (a->state == AST_PLAY) a->state = AST_PAUSE;
        else if (a->state == AST_PAUSE) a->state = AST_PLAY;
        a->prev_keys = keys;
        return;
    }
    if (pressed & AK_H) {
        if (a->state == AST_PLAY) a->state = AST_HELP;
        else if (a->state == AST_HELP) a->state = AST_PLAY;
        a->prev_keys = keys;
        return;
    }
    if (a->state != AST_PLAY) {
        a->prev_keys = keys;
        return;
    }
    if (dt <= 0.0f) dt = 0.016f;

    a->time += dt;

    /* Timers. */
    if (a->atk_cd > 0.0f) a->atk_cd -= dt;
    if (a->punch_t > 0.0f) a->punch_t -= dt;
    if (a->hurt_t > 0.0f) a->hurt_t = maxf(0.0f, a->hurt_t - dt * 1.6f);
    if (a->hitmarker_t > 0.0f) a->hitmarker_t -= dt;
    if (a->banner_t > 0.0f) a->banner_t -= dt;
    if (a->message_t > 0.0f) a->message_t -= dt;
    if (a->boost_t > 0.0f) a->boost_t -= dt;
    a->last_hurt_ago += dt;
    if (a->last_hurt_ago > 6.0f && a->hp < a->maxhp)
        a->hp = minf(a->maxhp, a->hp + 3.5f * dt);

    /* Look. */
    a->yaw -= mouse_dx * 0.0026f;
    a->pitch -= mouse_dy * 0.0026f;
    if (keys & AK_LEFT) a->yaw += dt * 1.9f;
    if (keys & AK_RIGHT) a->yaw -= dt * 1.9f;
    if (keys & AK_UP) a->pitch += dt * 1.4f;
    if (keys & AK_DOWN) a->pitch -= dt * 1.4f;
    a->pitch = clampf(a->pitch, -1.15f, 1.15f);
    a->yaw = norm_angle(a->yaw);

    /* Move. */
    {
        /* WASD moves; arrow keys only steer the look (handled above). */
        float fwd_in = ((keys & AK_W) ? 1.0f : 0.0f)
                     - ((keys & AK_S) ? 1.0f : 0.0f);
        float strafe = ((keys & AK_D) ? 1.0f : 0.0f)
                     - ((keys & AK_A) ? 1.0f : 0.0f);
        float len = sqrtf_(fwd_in * fwd_in + strafe * strafe);
        float speed = 5.2f;
        if (keys & AK_SHIFT) speed *= 1.45f;
        if (a->boost_t > 0.0f) speed *= 1.35f;
        if (len > 0.001f) {
            float fx = -sinf_(a->yaw), fz = -cosf_(a->yaw);
            float rx = cosf_(a->yaw), rz = -sinf_(a->yaw);
            a->px += (fx * fwd_in + rx * strafe) / len * speed * dt;
            a->pz += (fz * fwd_in + rz * strafe) / len * speed * dt;
            collide_entity(a, &a->px, &a->pz, 0.45f);
            a->bob_phase += dt * speed * 1.7f;
            a->bob_amt = minf(1.0f, a->bob_amt + dt * 6.0f);
        } else {
            a->bob_amt = maxf(0.0f, a->bob_amt - dt * 6.0f);
        }
    }
    a->eye_y = 1.62f + sinf_(a->bob_phase * 2.0f) * 0.045f * a->bob_amt;

    /* Attack (held Space / mouse button, gated by cooldown). */
    if ((keys & (AK_SPACE | AK_MOUSEATK)) && a->atk_cd <= 0.0f)
        player_attack(a);

    /* Spawning and wave flow. */
    if (a->spawn_queue > 0) {
        a->spawn_t -= dt;
        if (a->spawn_t <= 0.0f) {
            spawn_bot(a);
            a->spawn_queue--;
            a->spawn_t = 1.2f;
        }
    }
    alive = count_bots(a);
    if (a->spawn_queue == 0 && alive == 0 && !a->intermission_on) {
        a->intermission_on = 1;
        a->intermission_t = 2.5f;
        a->banner = 2; a->banner_t = 2.2f;
        a->score += a->wave * 50;
        a->sfx = ASFX_WAVE_CLEAR;
    }
    if (a->intermission_on) {
        a->intermission_t -= dt;
        if (a->intermission_t <= 0.0f) {
            a->intermission_on = 0;
            a->wave++;
            a->spawn_queue = wave_bot_count(a->wave);
            a->spawn_t = 0.4f;
            a->banner = 1; a->banner_t = 2.2f;
            a->sfx = ASFX_WAVE_START;
        }
    }

    /* Bots. */
    for (i = 0; i < ARENA_MAX_BOTS; i++)
        if (a->bots[i].active) update_bot(a, &a->bots[i], dt);
    /* Keep bots from overlapping each other. */
    for (i = 0; i < ARENA_MAX_BOTS; i++) {
        if (!a->bots[i].active) continue;
        for (j = i + 1; j < ARENA_MAX_BOTS; j++) {
            float dx, dz, dist, push;
            if (!a->bots[j].active) continue;
            dx = a->bots[j].x - a->bots[i].x;
            dz = a->bots[j].z - a->bots[i].z;
            dist = sqrtf_(dx * dx + dz * dz);
            if (dist < 1.15f && dist > 0.001f) {
                push = (1.15f - dist) * 0.5f;
                dx /= dist; dz /= dist;
                a->bots[i].x -= dx * push; a->bots[i].z -= dz * push;
                a->bots[j].x += dx * push; a->bots[j].z += dz * push;
            }
        }
    }

    /* Pickups. */
    for (i = 0; i < ARENA_MAX_PICKUPS; i++) {
        APickup *p = &a->pickups[i];
        float dx, dz, dist;
        if (!p->active) continue;
        p->phase += dt;
        dx = a->px - p->x; dz = a->pz - p->z;
        dist = sqrtf_(dx * dx + dz * dz);
        if (dist < 1.3f) {
            if (p->type == 0 && a->hp < a->maxhp) {
                a->hp = minf(a->maxhp, a->hp + 30.0f);
                a->message = 1; a->message_t = 1.6f;
                a->sfx = ASFX_PICKUP;
                burst(a, p->x, 1.0f, p->z, 0x3FD95F, 14, 3.0f);
                p->active = 0;
            } else if (p->type == 1) {
                a->boost_t = 6.0f;
                a->message = 2; a->message_t = 1.6f;
                a->sfx = ASFX_PICKUP;
                burst(a, p->x, 1.0f, p->z, 0xFFD166, 14, 3.0f);
                p->active = 0;
            }
        }
    }

    /* Particles and clouds. */
    for (i = 0; i < ARENA_MAX_PARTS; i++) {
        AParticle *p = &a->parts[i];
        if (p->life <= 0.0f) continue;
        p->life -= dt;
        p->vy -= 6.0f * dt;
        p->x += p->vx * dt;
        p->y += p->vy * dt;
        p->z += p->vz * dt;
        if (p->y < 0.05f) { p->y = 0.05f; p->vy = 0.0f; }
    }
    for (i = 0; i < ARENA_MAX_CLOUDS; i++) {
        a->clouds[i].x += dt * 0.4f;
        if (a->clouds[i].x > 30.0f) a->clouds[i].x = -30.0f;
    }

    a->prev_keys = keys;
}

int arena_sfx_take(Arena *a) {
    int s = a->sfx;
    a->sfx = ASFX_NONE;
    return s;
}

/* ------------------------------------------------------------------ */
/* Software renderer: painter-sorted shaded faces                     */
/* ------------------------------------------------------------------ */

typedef struct { float x, y, z; } AVec;

#define ARENA_MAX_FACES 640
#define FACE_MAXV 6
static ASceneFace g_faces[ARENA_MAX_FACES];
static int g_face_count;
static float g_focal, g_sinY, g_cosY, g_sinP, g_cosP;

static AVec vec3(float x, float y, float z) {
    AVec v; v.x = x; v.y = y; v.z = z; return v;
}
static AVec vsub(AVec a, AVec b) { return vec3(a.x - b.x, a.y - b.y, a.z - b.z); }
static AVec vcross(AVec a, AVec b) {
    return vec3(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x);
}
static float vdot(AVec a, AVec b) { return a.x * b.x + a.y * b.y + a.z * b.z; }

static AVec world_to_cam(const Arena *a, AVec w) {
    float dx = w.x - a->px;
    float dy = w.y - a->eye_y;
    float dz = w.z - a->pz;
    float cx = dx * g_cosY - dz * g_sinY;
    float cz0 = -dx * g_sinY - dz * g_cosY;
    AVec r;
    r.x = cx;
    r.y = dy * g_cosP - cz0 * g_sinP;
    r.z = dy * g_sinP + cz0 * g_cosP;
    return r;
}

static void add_face(const Arena *a, const AVec pts[4], uint32_t base_col, int force) {
    AVec e1, e2, nrm, center, cam_pos, to_cam;
    float len, shade, fog, depth;
    AVec cam[4], clipped[FACE_MAXV];
    int i, nin, nout;
    const float NEAR_Z = 0.35f;

    if (g_face_count >= ARENA_MAX_FACES) return;
    e1 = vsub(pts[1], pts[0]);
    e2 = vsub(pts[2], pts[0]);
    nrm = vcross(e1, e2);
    len = sqrtf_(vdot(nrm, nrm));
    if (len < 1e-8f) return;
    nrm.x /= len; nrm.y /= len; nrm.z /= len;

    center = vec3(0.0f, 0.0f, 0.0f);
    for (i = 0; i < 4; i++) {
        center.x += pts[i].x * 0.25f;
        center.y += pts[i].y * 0.25f;
        center.z += pts[i].z * 0.25f;
    }
    cam_pos = vec3(a->px, a->eye_y, a->pz);
    to_cam = vsub(cam_pos, center);
    if (!force && vdot(nrm, to_cam) <= 0.0f) return; /* back face */

    depth = 0.0f;
    for (i = 0; i < 4; i++) {
        cam[i] = world_to_cam(a, pts[i]);
        depth += cam[i].z * 0.25f;
    }
    if (depth < -5.0f) return;

    /* Clip against the near plane (Sutherland-Hodgman, single plane). */
    nin = 4; nout = 0;
    {
        AVec inbuf[FACE_MAXV];
        for (i = 0; i < 4; i++) inbuf[i] = cam[i];
        for (i = 0; i < nin; i++) {
            AVec cur = inbuf[i];
            AVec prv = inbuf[(i + nin - 1) % nin];
            int cur_in = cur.z >= NEAR_Z;
            int prv_in = prv.z >= NEAR_Z;
            if (cur_in != prv_in) {
                float t = (NEAR_Z - prv.z) / (cur.z - prv.z);
                AVec hit = vec3(prv.x + (cur.x - prv.x) * t,
                                prv.y + (cur.y - prv.y) * t,
                                NEAR_Z);
                if (nout < FACE_MAXV) clipped[nout++] = hit;
            }
            if (cur_in && nout < FACE_MAXV) clipped[nout++] = cur;
        }
    }
    if (nout < 3) return;

    /* Sun lighting + distance fog. */
    {
        AVec sun = vec3(-0.45f, 0.80f, -0.35f);
        float d = vdot(nrm, sun);
        uint32_t col;
        shade = 0.52f + 0.60f * maxf(0.0f, d);
        if (base_col == 0xF4F8FFu) shade = 1.0f; /* clouds stay bright white */
        col = scale_col(base_col, shade);
        fog = clampf((depth - 16.0f) / 44.0f, 0.0f, 1.0f) * 0.68f;
        col = mix_col(col, 0xBCD3E8, fog);

        g_faces[g_face_count].n = nout;
        g_faces[g_face_count].col = col;
        g_faces[g_face_count].depth = maxf(depth, 0.4f);
        for (i = 0; i < nout; i++) {
            g_faces[g_face_count].v[i].x = clipped[i].x;
            g_faces[g_face_count].v[i].y = clipped[i].y;
            g_faces[g_face_count].v[i].z = clipped[i].z;
        }
        g_face_count++;
    }
}

/* Local (lx,lz) rotated by angle around centre; local -Z is the front. */
static AVec rot_local(float cx, float cz, float ang, float lx, float y, float lz) {
    float c = cosf_(ang), s = sinf_(ang);
    return vec3(cx + lx * c + lz * s, y, cz - lx * s + lz * c);
}

static void add_rot_box(const Arena *a, float cx, float cz, float ang,
                        float w, float d, float y0, float y1,
                        uint32_t col, int force) {
    AVec c[8];
    float hw = w * 0.5f, hd = d * 0.5f;
    static const int faces[6][4] = {
        { 4, 7, 6, 5 }, /* top    */
        { 0, 1, 2, 3 }, /* bottom */
        { 0, 4, 5, 1 }, /* front (-Z local) */
        { 3, 2, 6, 7 }, /* back   */
        { 0, 3, 7, 4 }, /* left   */
        { 1, 5, 6, 2 }  /* right  */
    };
    int i, f;
    c[0] = rot_local(cx, cz, ang, -hw, y0, -hd);
    c[1] = rot_local(cx, cz, ang,  hw, y0, -hd);
    c[2] = rot_local(cx, cz, ang,  hw, y0,  hd);
    c[3] = rot_local(cx, cz, ang, -hw, y0,  hd);
    c[4] = rot_local(cx, cz, ang, -hw, y1, -hd);
    c[5] = rot_local(cx, cz, ang,  hw, y1, -hd);
    c[6] = rot_local(cx, cz, ang,  hw, y1,  hd);
    c[7] = rot_local(cx, cz, ang, -hw, y1,  hd);
    for (f = 0; f < 6; f++) {
        AVec pts[4];
        for (i = 0; i < 4; i++) pts[i] = c[faces[f][i]];
        add_face(a, pts, col, force);
    }
}

static void add_billboard(const Arena *a, AVec center, AVec right, AVec up,
                          float hw, float hh, uint32_t col) {
    AVec pts[4];
    pts[0] = vec3(center.x - right.x * hw - up.x * hh,
                  center.y - right.y * hw - up.y * hh,
                  center.z - right.z * hw - up.z * hh);
    pts[1] = vec3(center.x + right.x * hw - up.x * hh,
                  center.y + right.y * hw - up.y * hh,
                  center.z + right.z * hw - up.z * hh);
    pts[2] = vec3(center.x + right.x * hw + up.x * hh,
                  center.y + right.y * hw + up.y * hh,
                  center.z + right.z * hw + up.z * hh);
    pts[3] = vec3(center.x - right.x * hw + up.x * hh,
                  center.y - right.y * hw + up.y * hh,
                  center.z - right.z * hw + up.z * hh);
    add_face(a, pts, col, 1);
}

static void sort_faces(void) {
    int i, j;
    /* Sort far -> near (insertion sort, few hundred faces). */
    for (i = 1; i < g_face_count; i++) {
        ASceneFace tmp = g_faces[i];
        j = i - 1;
        while (j >= 0 && g_faces[j].depth < tmp.depth) {
            g_faces[j + 1] = g_faces[j];
            j--;
        }
        g_faces[j + 1] = tmp;
    }
}

static void draw_faces(Arena *a) {
    int i, k, y;
    float sx[FACE_MAXV], sy[FACE_MAXV];
    float cx = (float)a->fw * 0.5f;
    float cy = (float)a->fh * 0.5f;

    for (i = 0; i < g_face_count; i++) {
        ASceneFace *f = &g_faces[i];
        int ymin = a->fh, ymax = 0;
        for (k = 0; k < f->n; k++) {
            sx[k] = cx + g_focal * f->v[k].x / f->v[k].z;
            sy[k] = cy - g_focal * f->v[k].y / f->v[k].z;
            if ((int)sy[k] < ymin) ymin = (int)sy[k];
            if ((int)sy[k] > ymax) ymax = (int)sy[k];
        }
        if (ymin < 0) ymin = 0;
        if (ymax > a->fh - 1) ymax = a->fh - 1;
        for (y = ymin; y <= ymax; y++) {
            float xs[FACE_MAXV];
            int cnt = 0, e, s2;
            for (e = 0; e < f->n; e++) {
                int e2 = (e + 1) % f->n;
                float y0 = sy[e], y1 = sy[e2];
                if ((y0 <= (float)y && (float)y < y1) || (y1 <= (float)y && (float)y < y0)) {
                    float t = ((float)y - y0) / (y1 - y0);
                    xs[cnt++] = sx[e] + (sx[e2] - sx[e]) * t;
                }
            }
            if (cnt < 2) continue;
            for (e = 1; e < cnt; e++) {
                float v = xs[e];
                int m = e - 1;
                while (m >= 0 && xs[m] > v) { xs[m + 1] = xs[m]; m--; }
                xs[m + 1] = v;
            }
            for (s2 = 0; s2 + 1 < cnt; s2 += 2) {
                int x0 = (int)floorf_(xs[s2]);
                int x1 = (int)floorf_(xs[s2 + 1]) + 1;
                fill_rect(a, x0, y, x1, y + 1, f->col);
            }
        }
    }
}

/* ------------------------------------------------------------------ */
/* HUD                                                                */
/* ------------------------------------------------------------------ */

static void draw_hud(Arena *a) {
    char buf[64], num[16];
    int i, alive = count_bots(a);
    float frac = clampf(a->hp / a->maxhp, 0.0f, 1.0f);
    uint32_t hp_col = mix_col(0xE03A2E, 0x3FD95F, frac);

    /* Top-left status panel. */
    blend_rect(a, 12, 12, 298, 140, 0x0E1626, 0.88f);
    rect_outline(a, 12, 12, 298, 140, 0x5E7CA6, 2);
    draw_text_shadow(a, 22, 20, 2, "HP", 0xFFFFFF);
    fill_rect(a, 22, 44, 192, 60, 0x33161C);
    fill_rect(a, 24, 46, 24 + (int)(166.0f * frac), 58, hp_col);
    rect_outline(a, 22, 44, 192, 60, 0x8FA3BF, 2);
    fmt_int(num, (int)(a->hp + 0.5f));
    copy_str(buf, num); append_str(buf, "/100");
    draw_text_shadow(a, 202, 44, 2, buf, 0xFFFFFF);

    copy_str(buf, "ВОЛНА ");
    fmt_int(num, a->wave); append_str(buf, num);
    append_str(buf, "  СЧЁТ ");
    fmt_int(num, a->score); append_str(buf, num);
    draw_text_shadow(a, 22, 72, 2, buf, 0xCFE3FF);

    copy_str(buf, "БОТОВ ");
    fmt_int(num, alive + a->spawn_queue); append_str(buf, num);
    append_str(buf, "  УБИЙСТВ ");
    fmt_int(num, a->kills); append_str(buf, num);
    if (a->boost_t > 0.0f) append_str(buf, "  СКОРОСТЬ!");
    draw_text_shadow(a, 22, 102, 2, buf, a->boost_t > 0.0f ? 0xFFD166 : 0xCFE3FF);

    /* Top-right help panel. */
    blend_rect(a, a->fw - 262, 12, a->fw - 12, 64, 0x0E1626, 0.62f);
    rect_outline(a, a->fw - 262, 12, a->fw - 12, 64, 0x5E7CA6, 2);
    draw_text(a, a->fw - 252, 20, 1, "WASD — ДВИЖЕНИЕ, МЫШЬ — ОБЗОР", 0xCFE3FF);
    draw_text(a, a->fw - 252, 36, 1, "ПРОБЕЛ ИЛИ КЛИК — УДАР", 0xCFE3FF);
    draw_text(a, a->fw - 252, 52, 1, "SHIFT — БЕГ, P — ПАУЗА, H — ПОМОЩЬ", 0x9FB4D8);

    /* Minimap, bottom-left. */
    {
        int mx0 = 14, my0 = a->fh - 134;
        float fx = -sinf_(a->yaw), fz = -cosf_(a->yaw);
        blend_rect(a, mx0, my0, mx0 + 128, my0 + 128, 0x0E1626, 0.85f);
        rect_outline(a, mx0, my0, mx0 + 128, my0 + 128, 0x5E7CA6, 2);
        for (i = 0; i < a->box_count; i++) {
            const ABox *b = &a->boxes[i];
            int x0, y0, x1, y1;
            if (!b->solid) continue;
            x0 = mx0 + 6 + (int)((b->x - b->w * 0.5f + 20.0f) * 2.9f);
            x1 = mx0 + 6 + (int)((b->x + b->w * 0.5f + 20.0f) * 2.9f);
            y0 = my0 + 6 + (int)((b->z - b->d * 0.5f + 20.0f) * 2.9f);
            y1 = my0 + 6 + (int)((b->z + b->d * 0.5f + 20.0f) * 2.9f);
            if (b->w > 10.0f || b->d > 10.0f) continue; /* skip walls */
            fill_rect(a, x0, y0, x1, y1, 0x5E7CA6);
        }
        for (i = 0; i < ARENA_MAX_PICKUPS; i++) {
            int x, y;
            if (!a->pickups[i].active) continue;
            x = mx0 + 6 + (int)((a->pickups[i].x + 20.0f) * 2.9f);
            y = my0 + 6 + (int)((a->pickups[i].z + 20.0f) * 2.9f);
            fill_rect(a, x - 2, y - 2, x + 3, y + 3,
                      a->pickups[i].type == 0 ? 0x3FD95F : 0xFFD166);
        }
        for (i = 0; i < ARENA_MAX_BOTS; i++) {
            int x, y;
            if (!a->bots[i].active) continue;
            x = mx0 + 6 + (int)((a->bots[i].x + 20.0f) * 2.9f);
            y = my0 + 6 + (int)((a->bots[i].z + 20.0f) * 2.9f);
            fill_rect(a, x - 3, y - 3, x + 4, y + 4, BOT_COLS[a->bots[i].colidx]);
        }
        {
            int px = mx0 + 6 + (int)((a->px + 20.0f) * 2.9f);
            int py = my0 + 6 + (int)((a->pz + 20.0f) * 2.9f);
            int lx = mx0 + 6 + (int)((a->px + fx * 3.0f + 20.0f) * 2.9f);
            int ly = my0 + 6 + (int)((a->pz + fz * 3.0f + 20.0f) * 2.9f);
            draw_line(a, px, py, lx, ly, 0xFFFFFF);
            fill_rect(a, px - 3, py - 3, px + 4, py + 4, 0xFFFFFF);
        }
    }

    /* Crosshair. */
    {
        int cx = a->fw / 2, cy = a->fh / 2;
        fill_rect(a, cx - 8, cy - 1, cx - 3, cy + 1, 0xFFFFFF);
        fill_rect(a, cx + 3, cy - 1, cx + 8, cy + 1, 0xFFFFFF);
        fill_rect(a, cx - 1, cy - 8, cx + 1, cy - 3, 0xFFFFFF);
        fill_rect(a, cx - 1, cy + 3, cx + 1, cy + 8, 0xFFFFFF);
        fill_rect(a, cx - 1, cy - 1, cx + 1, cy + 1, 0xFFD166);
    }
    /* Hit marker. */
    if (a->hitmarker_t > 0.0f) {
        int cx = a->fw / 2, cy = a->fh / 2, d = 11;
        draw_line(a, cx - d - 6, cy - d - 6, cx - d, cy - d, 0xFF5A4D);
        draw_line(a, cx + d, cy - d, cx + d + 6, cy - d - 6, 0xFF5A4D);
        draw_line(a, cx - d - 6, cy + d + 6, cx - d, cy + d, 0xFF5A4D);
        draw_line(a, cx + d, cy + d, cx + d + 6, cy + d + 6, 0xFF5A4D);
    }

    /* Damage vignette and low-HP pulse. */
    if (a->hurt_t > 0.0f) {
        int th = 6 + (int)(20.0f * a->hurt_t);
        float al = a->hurt_t * 0.45f;
        blend_rect(a, 0, 0, a->fw, th, 0xC02727, al);
        blend_rect(a, 0, a->fh - th, a->fw, a->fh, 0xC02727, al);
        blend_rect(a, 0, 0, th, a->fh, 0xC02727, al);
        blend_rect(a, a->fw - th, 0, a->fw, a->fh, 0xC02727, al);
    }
    if (a->hp < 30.0f && a->state == AST_PLAY) {
        float pulse = 0.16f + 0.10f * sinf_(a->time * 6.0f);
        int th = 10;
        blend_rect(a, 0, 0, a->fw, th, 0xC02727, pulse);
        blend_rect(a, 0, a->fh - th, a->fw, a->fh, 0xC02727, pulse);
        blend_rect(a, 0, 0, th, a->fh, 0xC02727, pulse);
        blend_rect(a, a->fw - th, 0, a->fw, a->fh, 0xC02727, pulse);
    }

    /* Centre banner. */
    if (a->banner_t > 0.0f && a->banner != 0 && a->banner != 3) {
        if (a->banner == 1) {
            copy_str(buf, "ВОЛНА ");
            fmt_int(num, a->wave); append_str(buf, num);
            draw_text_center(a, a->fh / 4 - 26, 4, buf, 0xFFFFFF);
        } else if (a->banner == 2) {
            draw_text_center(a, a->fh / 4 - 26, 4, "ВОЛНА ПРОЙДЕНА!", 0xFFD166);
        }
    }
    if (a->message_t > 0.0f) {
        if (a->message == 1) draw_text_center(a, a->fh - 180, 2, "+30 HP", 0x3FD95F);
        else if (a->message == 2) draw_text_center(a, a->fh - 180, 2, "СКОРОСТЬ!", 0xFFD166);
    }
}

static void draw_glove(Arena *a) {
    float swing = 0.0f;
    int fx, fy;
    if (a->punch_t > 0.0f) {
        float pr = 1.0f - a->punch_t / 0.22f;
        swing = sinf_(pr * A_PI);
    }
    fx = a->fw - 196 + (int)(sinf_(a->bob_phase) * 6.0f * a->bob_amt)
           - (int)(swing * 46.0f);
    fy = a->fh - 168 + (int)(swing * 30.0f)
           + (int)(cosf_(a->bob_phase * 0.5f) * 4.0f * a->bob_amt);
    /* Shadow, cuff, glove body and highlight (blocky shapes). */
    blend_rect(a, fx + 6, fy + 6, fx + 126, fy + 150, 0x000000, 0.35f);
    fill_rect(a, fx + 18, fy + 104, fx + 118, fy + 150, 0xF2EFE6);
    rect_outline(a, fx + 18, fy + 104, fx + 118, fy + 150, 0xB8B2A2, 3);
    fill_rect(a, fx, fy, fx + 120, fy + 112, 0xD63A3A);
    fill_rect(a, fx, fy + 88, fx + 120, fy + 112, 0xB12B2B);
    fill_rect(a, fx + 10, fy + 12, fx + 44, fy + 52, 0xF0776A);
    rect_outline(a, fx, fy, fx + 120, fy + 112, 0x8E2222, 3);
    /* Knuckle bumps. */
    fill_rect(a, fx + 8, fy - 12, fx + 34, fy + 2, 0xD63A3A);
    fill_rect(a, fx + 46, fy - 16, fx + 72, fy + 2, 0xD63A3A);
    fill_rect(a, fx + 84, fy - 12, fx + 110, fy + 2, 0xD63A3A);
    rect_outline(a, fx + 8, fy - 12, fx + 34, fy + 2, 0x8E2222, 2);
    rect_outline(a, fx + 46, fy - 16, fx + 72, fy + 2, 0x8E2222, 2);
    rect_outline(a, fx + 84, fy - 12, fx + 110, fy + 2, 0x8E2222, 2);
}

static void draw_overlay_panel(Arena *a, int w, int h) {
    int x0 = a->fw / 2 - w / 2;
    int y0 = a->fh / 2 - h / 2;
    blend_rect(a, 0, 0, a->fw, a->fh, 0x05080F, 0.62f);
    blend_rect(a, x0, y0, x0 + w, y0 + h, 0x101A2E, 0.96f);
    rect_outline(a, x0, y0, x0 + w, y0 + h, 0x7E97BD, 3);
}

static void draw_state_overlays(Arena *a) {
    char buf[64], num[16];
    if (a->state == AST_PAUSE) {
        draw_overlay_panel(a, 430, 210);
        draw_text_center(a, a->fh / 2 - 78, 4, "ПАУЗА", 0xFFFFFF);
        draw_text_center(a, a->fh / 2 - 20, 2, "НАЖМИТЕ P — ПРОДОЛЖИТЬ", 0xCFE3FF);
        draw_text_center(a, a->fh / 2 + 24, 1, "WASD — ДВИЖЕНИЕ, ПРОБЕЛ/КЛИК — УДАР, R — ЗАНОВО", 0x9FB4D8);
    } else if (a->state == AST_HELP) {
        int y = a->fh / 2 - 150;
        draw_overlay_panel(a, 560, 330);
        draw_text_center(a, y, 3, "КАК ИГРАТЬ", 0xFFFFFF); y += 42;
        draw_text_center(a, y, 2, "ОТБИВАЙТЕСЬ ОТ ВОЛН КУБ-БОТОВ", 0xCFE3FF); y += 34;
        draw_text_center(a, y, 2, "WASD / СТРЕЛКИ — ДВИЖЕНИЕ И ОБЗОР", 0xCFE3FF); y += 30;
        draw_text_center(a, y, 2, "ПРОБЕЛ ИЛИ КЛИК — УДАР, SHIFT — БЕГ", 0xCFE3FF); y += 30;
        draw_text_center(a, y, 2, "ЗЕЛЁНЫЙ ЯЩИК +30 HP, ЗОЛОТОЙ — СКОРОСТЬ", 0xCFE3FF); y += 30;
        draw_text_center(a, y, 2, "P — ПАУЗА, R — ЗАНОВО, H — ЗАКРЫТЬ", 0xCFE3FF); y += 40;
        draw_text_center(a, y, 1, "КАЖДАЯ ВОЛНА СИЛЬНЕЕ. УДАЧИ!", 0xFFD166);
    } else if (a->state == AST_DEAD) {
        draw_overlay_panel(a, 490, 250);
        draw_text_center(a, a->fh / 2 - 92, 5, "ВЫ ПОГИБЛИ", 0xFF5A4D);
        copy_str(buf, "СЧЁТ ");
        fmt_int(num, a->score); append_str(buf, num);
        append_str(buf, "  ВОЛНА ");
        fmt_int(num, a->wave); append_str(buf, num);
        draw_text_center(a, a->fh / 2 - 16, 2, buf, 0xFFFFFF);
        copy_str(buf, "УБИЙСТВ ");
        fmt_int(num, a->kills); append_str(buf, num);
        draw_text_center(a, a->fh / 2 + 22, 2, buf, 0xCFE3FF);
        draw_text_center(a, a->fh / 2 + 70, 2, "НАЖМИТЕ R — ЕЩЁ РАЗ", 0xFFD166);
    }
}

/* ------------------------------------------------------------------ */
/* Render                                                             */
/* ------------------------------------------------------------------ */

static AVec g_rightW, g_upW;

static void scene_begin(Arena *a) {
    a->eye_y = 1.62f + sinf_(a->bob_phase * 2.0f) * 0.045f * a->bob_amt;
    g_sinY = sinf_(a->yaw); g_cosY = cosf_(a->yaw);
    g_sinP = sinf_(a->pitch); g_cosP = cosf_(a->pitch);
    g_focal = (float)a->fh * 0.5f / 0.767327f;
    g_face_count = 0;

}

static void collect_world(Arena *a) {
    int i;
    /* Ground far outside the arena, then the checker floor. */
    {
        AVec pts[4];
        pts[0] = vec3(-80.0f, -0.02f, -80.0f);
        pts[1] = vec3(-80.0f, -0.02f,  80.0f);
        pts[2] = vec3( 80.0f, -0.02f,  80.0f);
        pts[3] = vec3( 80.0f, -0.02f, -80.0f);
        add_face(a, pts, 0x6E9A72, 1);
    }
    for (i = 0; i < 10; i++) {
        int j;
        for (j = 0; j < 10; j++) {
            float x0 = -20.0f + (float)i * 4.0f;
            float z0 = -20.0f + (float)j * 4.0f;
            AVec pts[4];
            uint32_t col = ((i + j) & 1) ? 0x50935A : 0x5CA463;
            pts[0] = vec3(x0, 0.0f, z0);
            pts[1] = vec3(x0, 0.0f, z0 + 4.0f);
            pts[2] = vec3(x0 + 4.0f, 0.0f, z0 + 4.0f);
            pts[3] = vec3(x0 + 4.0f, 0.0f, z0);
            add_face(a, pts, col, 1);
        }
    }

    /* Clouds: a flat base with a smaller puff on top. */
    for (i = 0; i < ARENA_MAX_CLOUDS; i++) {
        add_rot_box(a, a->clouds[i].x, a->clouds[i].z, 0.0f,
                    6.0f, 2.2f, 14.5f, 15.0f, 0xF4F8FF, 1);
        add_rot_box(a, a->clouds[i].x + 1.2f, a->clouds[i].z, 0.0f,
                    3.4f, 1.6f, 15.0f, 15.55f, 0xF4F8FF, 1);
    }

    /* Static boxes (walls, crates, pillars). */
    for (i = 0; i < a->box_count; i++) {
        const ABox *b = &a->boxes[i];
        add_rot_box(a, b->x, b->z, 0.0f, b->w, b->d, b->y0, b->y0 + b->h, b->col, 0);
    }

    /* Pickups. */
    for (i = 0; i < ARENA_MAX_PICKUPS; i++) {
        const APickup *p = &a->pickups[i];
        float bob, ang;
        if (!p->active) continue;
        bob = 0.62f + sinf_(p->phase * 3.0f) * 0.12f;
        ang = p->phase * 1.7f;
        if (p->type == 0) {
            add_rot_box(a, p->x, p->z, ang, 0.66f, 0.66f, bob - 0.33f, bob + 0.33f, 0xF5F5F0, 0);
            add_rot_box(a, p->x, p->z, ang, 0.5f, 0.16f, bob + 0.33f, bob + 0.44f, 0xD63A3A, 0);
            add_rot_box(a, p->x, p->z, ang, 0.16f, 0.5f, bob + 0.33f, bob + 0.44f, 0xD63A3A, 0);
        } else {
            add_rot_box(a, p->x, p->z, ang, 0.55f, 0.55f, bob - 0.28f, bob + 0.28f, 0xFFC93C, 0);
            add_rot_box(a, p->x, p->z, ang, 0.62f, 0.62f, bob - 0.28f, bob - 0.12f, 0x8A5A2B, 0);
        }
    }

    /* Camera basis for billboards (health bars). */
    g_rightW = vec3(g_cosY, 0.0f, -g_sinY);
    { AVec fwd_full = vec3(-g_sinY * g_cosP, g_sinP, -g_cosY * g_cosP);
      g_upW = vcross(g_rightW, fwd_full); }

    /* Bots: body, head, cap, arms, eyes, health bar. */
    for (i = 0; i < ARENA_MAX_BOTS; i++) {
        const ABot *b = &a->bots[i];
        float rx, rz, fx, fz;
        uint32_t col, head_col;
        AVec eye_pts[4];
        int s;
        if (!b->active) continue;
        fx = -sinf_(b->yaw); fz = -cosf_(b->yaw);
        rx = b->x + fx * maxf(0.0f, b->lunge) * 1.4f;
        rz = b->z + fz * maxf(0.0f, b->lunge) * 1.4f;
        col = BOT_COLS[b->colidx];
        if (b->flash > 0.0f) col = mix_col(col, 0xFFFFFF, clampf(b->flash / 0.18f, 0.0f, 1.0f) * 0.75f);
        head_col = scale_col(col, 1.18f);

        add_rot_box(a, rx, rz, b->yaw, 0.95f, 0.95f, 0.0f, 1.05f, col, 0);
        add_rot_box(a, rx, rz, b->yaw, 0.72f, 0.72f, 1.05f, 1.78f, head_col, 0);
        add_rot_box(a, rx, rz, b->yaw, 0.82f, 0.82f, 1.78f, 1.94f, scale_col(col, 0.72f), 0);
        for (s = -1; s <= 1; s += 2) {
            AVec ac = rot_local(rx, rz, b->yaw, (float)s * 0.64f, 0.0f, 0.0f);
            add_rot_box(a, ac.x, ac.z, b->yaw, 0.28f, 0.28f, 0.3f, 1.0f, scale_col(col, 0.85f), 0);
        }
        /* Eyes and mouth on the front of the head. */
        for (s = -1; s <= 1; s += 2) {
            float cx = (float)s * 0.18f;
            eye_pts[0] = rot_local(rx, rz, b->yaw, cx - 0.08f, 1.36f, -0.375f);
            eye_pts[1] = rot_local(rx, rz, b->yaw, cx + 0.08f, 1.36f, -0.375f);
            eye_pts[2] = rot_local(rx, rz, b->yaw, cx + 0.08f, 1.54f, -0.375f);
            eye_pts[3] = rot_local(rx, rz, b->yaw, cx - 0.08f, 1.54f, -0.375f);
            add_face(a, eye_pts, 0x14161C, 1);
        }
        eye_pts[0] = rot_local(rx, rz, b->yaw, -0.15f, 1.18f, -0.375f);
        eye_pts[1] = rot_local(rx, rz, b->yaw, 0.15f, 1.18f, -0.375f);
        eye_pts[2] = rot_local(rx, rz, b->yaw, 0.15f, 1.25f, -0.375f);
        eye_pts[3] = rot_local(rx, rz, b->yaw, -0.15f, 1.25f, -0.375f);
        add_face(a, eye_pts, 0x14161C, 1);

        /* Health bar billboard. */
        if (b->hp < b->maxhp - 0.5f) {
            AVec center = vec3(rx, 2.3f, rz);
            float frac = clampf(b->hp / b->maxhp, 0.0f, 1.0f);
            float hwf = 0.55f * frac;
            AVec fg_center = vec3(center.x + g_rightW.x * (hwf - 0.55f),
                                  center.y + g_rightW.y * (hwf - 0.55f),
                                  center.z + g_rightW.z * (hwf - 0.55f));
            add_billboard(a, center, g_rightW, g_upW, 0.55f, 0.09f, 0x30161A);
            if (hwf > 0.01f)
                add_billboard(a, fg_center, g_rightW, g_upW, hwf, 0.09f,
                              mix_col(0xE03A2E, 0x3FD95F, frac));
        }
    }
}

void arena_render(Arena *a) {
    int i, x, y;
    float horizon_y;
    if (!a->fb || a->fw <= 0 || a->fh <= 0) return;
    scene_begin(a);
    /* Sky gradient. */
    horizon_y = (float)a->fh * 0.5f + g_focal * (g_sinP / maxf(g_cosP, 0.001f));
    for (y = 0; y < a->fh; y++) {
        uint32_t col;
        if ((float)y < horizon_y) {
            float t = horizon_y > 1.0f ? (float)y / horizon_y : 1.0f;
            col = mix_col(0x4A82C8, 0xBCD3E8, clampf(t, 0.0f, 1.0f));
        } else {
            col = 0xBCD3E8;
        }
        for (x = 0; x < a->fw; x++) a->fb[y * a->fw + x] = 0xFF000000u | col;
    }

    /* Sun (drawn before the world so walls can occlude it). */
    {
        AVec sun_pos = vec3(a->px - 0.35f * 60.0f, a->eye_y + 0.42f * 60.0f, a->pz - 0.84f * 60.0f);
        AVec sc = world_to_cam(a, sun_pos);
        if (sc.z > 1.0f) {
            int sxp = a->fw / 2 + (int)(g_focal * sc.x / sc.z);
            int syp = a->fh / 2 - (int)(g_focal * sc.y / sc.z);
            int r = (int)clampf(g_focal * 0.045f, 8.0f, 42.0f);
            if (sxp > -r * 2 && sxp < a->fw + r * 2 && syp > -r * 2 && syp < a->fh + r * 2) {
                fill_circle_blend(a, sxp, syp, r * 2, 0xFFE9A8, 0.20f);
                fill_circle_blend(a, sxp, syp, r, 0xFFDD77, 0.95f);
            }
        }
    }

    collect_world(a);
    sort_faces();
    draw_faces(a);

    /* Particles (screen-space squares sized by depth). */
    for (i = 0; i < ARENA_MAX_PARTS; i++) {
        const AParticle *p = &a->parts[i];
        AVec c;
        int sxp, syp, sz;
        float lf;
        if (p->life <= 0.0f) continue;
        c = world_to_cam(a, vec3(p->x, p->y, p->z));
        if (c.z < 0.3f) continue;
        sxp = a->fw / 2 + (int)(g_focal * c.x / c.z);
        syp = a->fh / 2 - (int)(g_focal * c.y / c.z);
        sz = (int)clampf(g_focal * p->size / c.z, 1.0f, 10.0f);
        lf = 0.35f + 0.65f * clampf(p->life / p->maxlife, 0.0f, 1.0f);
        fill_rect(a, sxp - sz / 2, syp - sz / 2, sxp + sz / 2 + 1, syp + sz / 2 + 1,
                  scale_col(p->col, lf));
    }

    if (a->state != AST_DEAD) {
        draw_glove(a);
        draw_hud(a);
    }
    draw_state_overlays(a);
}

/* ------------------------------------------------------------------ */
/* GPU path accessors (see arena.h). The face list is filled by       */
/* arena_gpu_prepare() exactly like the software renderer fills it.   */
/* ------------------------------------------------------------------ */

void arena_gpu_prepare(Arena *a) {
    if (!a->fb) return;
    scene_begin(a);
    collect_world(a);
    sort_faces();
}

const ASceneFace *arena_gpu_faces(Arena *a, int *count_out) {
    (void)a;
    if (count_out) *count_out = g_face_count;
    return g_faces;
}

float arena_gpu_focal(Arena *a) {
    (void)a;
    return g_focal;
}

void arena_gpu_project(Arena *a, float cx, float cy, float cz, float *sx, float *sy) {
    if (cz < 0.001f) cz = 0.001f;
    *sx = (float)a->fw * 0.5f + g_focal * cx / cz;
    *sy = (float)a->fh * 0.5f - g_focal * cy / cz;
}

int arena_gpu_world_to_screen(Arena *a, float wx, float wy, float wz,
                              float *sx, float *sy, float *depth) {
    AVec c = world_to_cam(a, vec3(wx, wy, wz));
    if (depth) *depth = c.z;
    if (c.z < 0.3f) return 0;
    arena_gpu_project(a, c.x, c.y, c.z, sx, sy);
    return 1;
}

void arena_gpu_sky(Arena *a, float *horizon_y, uint32_t *top, uint32_t *horizon) {
    if (horizon_y)
        *horizon_y = (float)a->fh * 0.5f +
                     g_focal * (g_sinP / maxf(g_cosP, 0.001f));
    if (top) *top = 0x4A82C8;
    if (horizon) *horizon = 0xBCD3E8;
}

int arena_gpu_sun(Arena *a, float *sx, float *sy, float *radius_px) {
    AVec sun_pos = vec3(a->px - 0.35f * 60.0f, a->eye_y + 0.42f * 60.0f,
                        a->pz - 0.84f * 60.0f);
    AVec sc = world_to_cam(a, sun_pos);
    if (sc.z <= 1.0f) return 0;
    arena_gpu_project(a, sc.x, sc.y, sc.z, sx, sy);
    if (radius_px)
        *radius_px = clampf(g_focal * 0.045f, 8.0f, 42.0f);
    return 1;
}

void arena_render_overlay(Arena *a, uint32_t *fb) {
    uint32_t *save = a->fb;
    int i, n = a->fw * a->fh;
    if (!fb || a->fw <= 0 || a->fh <= 0) return;
    for (i = 0; i < n; i++) fb[i] = 0;
    g_alpha_mode = 1;
    a->fb = fb;
    if (a->state != AST_DEAD) {
        draw_glove(a);
        draw_hud(a);
    }
    draw_state_overlays(a);
    g_alpha_mode = 0;
    a->fb = save;
}
