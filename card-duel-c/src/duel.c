/*
 * Card Duel core: rules, AI, animations and the software renderer.
 * Copyright (C) 2026 Dmitry Gustenev (Dimasi4ek229). All rights reserved.
 * Original code written from scratch for this project (see duel.h).
 * Port of the web version in ../../card-game/ - same cards and rules.
 */
#include "duel.h"

#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "font_outlines.h"

/* ------------------------------------------------------------------ */
/* Helpers                                                            */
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

static int chan_r(uint32_t c) { return (int)((c >> 16) & 0xFFu); }
static int chan_g(uint32_t c) { return (int)((c >> 8) & 0xFFu); }
static int chan_b(uint32_t c) { return (int)(c & 0xFFu); }

static uint32_t mix_col(uint32_t c1, uint32_t c2, float t) {
    t = clampf_(t, 0.0f, 1.0f);
    return pack_col((int)((float)chan_r(c1) + ((float)chan_r(c2) - (float)chan_r(c1)) * t),
                    (int)((float)chan_g(c1) + ((float)chan_g(c2) - (float)chan_g(c1)) * t),
                    (int)((float)chan_b(c1) + ((float)chan_b(c2) - (float)chan_b(c1)) * t));
}

static uint32_t shade_col(uint32_t c, float f) {
    return pack_col((int)((float)chan_r(c) * f),
                    (int)((float)chan_g(c) * f),
                    (int)((float)chan_b(c) * f));
}

/* The framebuffer is opaque: alpha compositing always keeps A=255. */
static int g_alpha_mode = 0;

static void blend_px(Duel *d, int x, int y, uint32_t col, float alpha) {
    uint32_t cur;
    float ia;
    if (x < 0 || y < 0 || x >= d->fw || y >= d->fh) return;
    if (alpha <= 0.0f) return;
    cur = d->fb[y * d->fw + x];
    if (alpha >= 1.0f) {
        d->fb[y * d->fw + x] = 0xFF000000u | col;
        return;
    }
    ia = 1.0f - alpha;
    d->fb[y * d->fw + x] = 0xFF000000u | pack_col(
        (int)((float)chan_r(col) * alpha + (float)chan_r(cur) * ia),
        (int)((float)chan_g(col) * alpha + (float)chan_g(cur) * ia),
        (int)((float)chan_b(col) * alpha + (float)chan_b(cur) * ia));
    (void)g_alpha_mode;
}

static void put_px(Duel *d, int x, int y, uint32_t col) {
    blend_px(d, x, y, col, 1.0f);
}

static void fill_rect(Duel *d, int x, int y, int w, int h, uint32_t col) {
    int i, j;
    for (j = y; j < y + h; j++)
        for (i = x; i < x + w; i++)
            put_px(d, i, j, col);
}

static void fill_rect_alpha(Duel *d, int x, int y, int w, int h, uint32_t col, float a) {
    int i, j;
    for (j = y; j < y + h; j++)
        for (i = x; i < x + w; i++)
            blend_px(d, i, j, col, a);
}

static void rect_outline(Duel *d, int x, int y, int w, int h, uint32_t col, int t) {
    int j;
    for (j = 0; j < t; j++) {
        fill_rect(d, x, y + j, w, 1, col);
        fill_rect(d, x, y + h - 1 - j, w, 1, col);
        fill_rect(d, x + j, y, 1, h, col);
        fill_rect(d, x + w - 1 - j, y, 1, h, col);
    }
}

static void fill_circle(Duel *d, float cx, float cy, float r, uint32_t col) {
    int x0 = (int)floorf(cx - r), x1 = (int)ceilf(cx + r);
    int y0 = (int)floorf(cy - r), y1 = (int)ceilf(cy + r);
    int x, y;
    for (y = y0; y <= y1; y++) {
        for (x = x0; x <= x1; x++) {
            float dx = (float)x + 0.5f - cx;
            float dy = (float)y + 0.5f - cy;
            if (dx * dx + dy * dy <= r * r) put_px(d, x, y, col);
        }
    }
}

static void ring_circle(Duel *d, float cx, float cy, float r, float thick, uint32_t col) {
    int x0 = (int)floorf(cx - r - 1), x1 = (int)ceilf(cx + r + 1);
    int y0 = (int)floorf(cy - r - 1), y1 = (int)ceilf(cy + r + 1);
    int x, y;
    for (y = y0; y <= y1; y++) {
        for (x = x0; x <= x1; x++) {
            float dx = (float)x + 0.5f - cx;
            float dy = (float)y + 0.5f - cy;
            float dist = sqrtf(dx * dx + dy * dy);
            if (fabsf(dist - r) <= thick * 0.5f) put_px(d, x, y, col);
        }
    }
}

static void fill_tri(Duel *d, float x0, float y0, float x1, float y1,
                     float x2, float y2, uint32_t col) {
    float minx = fminf(x0, fminf(x1, x2)), maxx = fmaxf(x0, fmaxf(x1, x2));
    float miny = fminf(y0, fminf(y1, y2)), maxy = fmaxf(y0, fmaxf(y1, y2));
    float area = (x1 - x0) * (y2 - y0) - (y1 - y0) * (x2 - x0);
    int ix0, ix1, iy0, iy1, px, py;
    if (area == 0.0f) return;
    ix0 = (int)floorf(minx); ix1 = (int)floorf(maxx);
    iy0 = (int)floorf(miny); iy1 = (int)floorf(maxy);
    for (py = iy0; py <= iy1; py++) {
        float cy = (float)py + 0.5f;
        for (px = ix0; px <= ix1; px++) {
            float cx = (float)px + 0.5f;
            float w0 = (x1 - x0) * (cy - y0) - (y1 - y0) * (cx - x0);
            float w1 = (x2 - x1) * (cy - y1) - (y2 - y1) * (cx - x1);
            float w2 = (x0 - x2) * (cy - y2) - (y0 - y2) * (cx - x2);
            if (area > 0.0f) {
                if (w0 >= -0.01f && w1 >= -0.01f && w2 >= -0.01f) put_px(d, px, py, col);
            } else {
                if (w0 <= 0.01f && w1 <= 0.01f && w2 <= 0.01f) put_px(d, px, py, col);
            }
        }
    }
}

static void fill_poly(Duel *d, const float *pts, int n, uint32_t col) {
    int i;
    for (i = 1; i + 1 < n; i++)
        fill_tri(d, pts[0], pts[1], pts[2 * i], pts[2 * i + 1],
                 pts[2 * i + 2], pts[2 * i + 3], col);
}

static void thick_line(Duel *d, float x0, float y0, float x1, float y1,
                       float thick, uint32_t col) {
    float dx = x1 - x0, dy = y1 - y0;
    float len = sqrtf(dx * dx + dy * dy);
    int steps = (int)(len) + 1, i;
    if (steps < 1) steps = 1;
    for (i = 0; i <= steps; i++) {
        float t = (float)i / (float)steps;
        fill_circle(d, x0 + dx * t, y0 + dy * t, thick * 0.5f, col);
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

static void raster_glyph(Duel *a, const CAFontGlyph *g, float origin_x,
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

static void draw_text(Duel *a, int x, int y, int scale, const char *s, uint32_t col) {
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

static void draw_text_shadow(Duel *a, int x, int y, int scale, const char *s, uint32_t col) {
    draw_text(a, x + scale, y + scale, scale, s, 0x10131C);
    draw_text(a, x, y, scale, s, col);
}

/* ------------------------------------------------------------------ */
/* Cards                                                              */
/* ------------------------------------------------------------------ */

static const DuelCardDef g_defs[DUEL_DEFS] = {
    /* name, text, class, cost, dmg, shield, heal, mana, draw, buff, count, icon */
    { "Искра", "2 урона", CC_ATTACK, 1, 2,0,0,0,0,0, 3, DICON_BOLT },
    { "Клинок", "4 урона", CC_ATTACK, 2, 4,0,0,0,0,0, 3, DICON_SWORD },
    { "Огненный шар", "6 урона", CC_ATTACK, 3, 6,0,0,0,0,0, 2, DICON_FLAME },
    { "Морозная стрела", "3 урона, добор 1", CC_ATTACK, 2, 3,0,0,0,1,0, 2, DICON_FROST },
    { "Гроза", "9 урона", CC_ATTACK, 5, 9,0,0,0,0,0, 1, DICON_STORM },
    { "Тёмный удар", "7 урона", CC_ATTACK, 4, 7,0,0,0,0,0, 1, DICON_SKULL },
    { "Щит", "+4 щита", CC_SHIELD, 1, 0,4,0,0,0,0, 2, DICON_SHIELD },
    { "Ледяная стена", "+8 щитов", CC_SHIELD, 3, 0,8,0,0,0,0, 1, DICON_WALL },
    { "Лечение", "+5 HP", CC_HEAL, 2, 0,0,5,0,0,0, 2, DICON_HEART },
    { "Благословение", "+8 HP", CC_HEAL, 3, 0,0,8,0,0,0, 1, DICON_SPARKLE },
    { "Мана", "+2 маны", CC_MANA, 0, 0,0,0,2,0,0, 2, DICON_CRYSTAL },
    { "Свиток", "Добор 2", CC_DRAW, 1, 0,0,0,0,2,0, 2, DICON_SCROLL },
    { "Воодушевление", "+2 к урону атак", CC_BUFF, 1, 0,0,0,0,0,2, 1, DICON_CROSSSWORDS },
    { "Звезда", "4 урона, +4 щита", CC_STAR, 4, 4,4,0,0,0,0, 1, DICON_STAR },
};

static const uint32_t g_class_border[7] = {
    0xFF8A5Cu, 0x5CC8FFu, 0x60D394u, 0xC084FCu, 0x67E8F9u, 0xFFD166u, 0xFFD166u
};
static const uint32_t g_class_bg[7] = {
    0x3D211Du, 0x16324Au, 0x173A2Au, 0x2E1D47u, 0x14333Du, 0x3D2F14u, 0x3A2A5Cu
};

/* ------------------------------------------------------------------ */
/* RNG / log / fx                                                     */
/* ------------------------------------------------------------------ */

static uint32_t rng_next(Duel *d) {
    uint32_t x = d->rng;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    d->rng = x;
    return x;
}

static int rng_range(Duel *d, int n) {
    if (n <= 0) return 0;
    return (int)(rng_next(d) % (uint32_t)n);
}

static void shuffle_ints(Duel *d, int *a, int n) {
    int i;
    for (i = n - 1; i > 0; i--) {
        int j = rng_range(d, i + 1);
        int t = a[i]; a[i] = a[j]; a[j] = t;
    }
}

static void log_add(Duel *d, const char *fmt, ...) {
    char buf[128];
    va_list ap;
    int i;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    /* newest first */
    for (i = DUEL_LOG_LINES - 1; i > 0; i--)
        memcpy(d->log_lines[i], d->log_lines[i - 1], sizeof(d->log_lines[i]));
    memcpy(d->log_lines[0], buf, sizeof(d->log_lines[0]) - 1);
    d->log_lines[0][sizeof(d->log_lines[0]) - 1] = 0;
    if (d->log_n < DUEL_LOG_LINES) d->log_n++;
}

static void sfx_on(Duel *d, int ev) {
    if (!d->muted) d->sfx_mask |= (1 << ev);
}

static void burst(Duel *d, float cx, float cy, uint32_t col, int n) {
    int i;
    for (i = 0; i < n; i++) {
        DuelParticle *p = &d->parts[d->part_cursor];
        float ang = (rng_next(d) % 628u) / 100.0f;
        float spd = 40.0f + (float)(rng_next(d) % 160u);
        d->part_cursor = (d->part_cursor + 1) % DUEL_PARTS;
        p->x = cx; p->y = cy;
        p->vx = cosf(ang) * spd;
        p->vy = sinf(ang) * spd - 40.0f;
        p->life = p->max_life = 0.45f + (float)(rng_next(d) % 40u) / 100.0f;
        p->col = col;
        p->size = 2.0f + (float)(rng_next(d) % 3u);
    }
}

static void floater(Duel *d, float x, float y, const char *text, uint32_t col) {
    DuelFloater *f = &d->floats[d->float_cursor];
    int i;
    d->float_cursor = (d->float_cursor + 1) % DUEL_FLOATS;
    f->x = x; f->y = y;
    f->t = 0.0f; f->dur = 1.0f;
    f->col = col;
    for (i = 0; text[i] && i < (int)sizeof(f->text) - 1; i++) f->text[i] = text[i];
    f->text[i] = 0;
}

static void set_banner(Duel *d, const char *text) {
    int i;
    for (i = 0; text[i] && i < (int)sizeof(d->banner) - 1; i++) d->banner[i] = text[i];
    d->banner[i] = 0;
    d->banner_t = 1.1f;
}

/* ------------------------------------------------------------------ */
/* Layout                                                             */
/* ------------------------------------------------------------------ */

#define CARD_W 118
#define CARD_H 150
#define CARD_GAP 8

static void avatar_pos(int enemy, float *x, float *y) {
    *x = 92.0f;
    *y = enemy ? 76.0f : 408.0f;
}

static void slot_rect(int *x, int *y, int *w, int *h) {
    *x = 300; *y = 168; *w = 156; *h = 198;
}

void duel_card_rect(const Duel *d, int idx, int *x, int *y, int *w, int *h) {
    int n = d->player.hand_n;
    int total = n > 0 ? n * CARD_W + (n - 1) * CARD_GAP : 0;
    int x0 = (d->fw - total) / 2;
    int mid2 = n - 1; /* twice the middle index */
    int dy = 0;
    if (n > 1) {
        int off = abs(2 * idx - mid2);
        dy = (off * off) / 4;
    }
    *x = x0 + idx * (CARD_W + CARD_GAP);
    *y = d->fh - 14 - CARD_H + dy;
    *w = CARD_W;
    *h = CARD_H;
}

static void end_turn_rect(const Duel *d, int *x, int *y, int *w, int *h) {
    *x = d->fw - 24 - 150;
    *y = d->fh - 14 - CARD_H - 48;
    *w = 150;
    *h = 40;
}

static void surrender_rect(const Duel *d, int *x, int *y, int *w, int *h) {
    *x = d->fw - 24 - 150 - 10 - 128;
    *y = d->fh - 14 - CARD_H - 48;
    *w = 128;
    *h = 40;
}

void duel_end_turn_rect(const Duel *d, int *x, int *y, int *w, int *h) {
    end_turn_rect(d, x, y, w, h);
}

/* Menu / over overlay geometry (1280x720 design). */
static void menu_panel_rect(int *x, int *y, int *w, int *h) {
    *x = 360; *y = 120; *w = 560; *h = 460;
}
static void menu_diff_rect(int i, int *x, int *y, int *w, int *h) {
    *x = 396 + i * 176;
    *y = 360;
    *w = 160;
    *h = 54;
}

void duel_start_rect(const Duel *d, int *x, int *y, int *w, int *h) {
    (void)d;
    *x = 510; *y = 448; *w = 260; *h = 58;
}

static void over_again_rect(int *x, int *y, int *w, int *h) {
    *x = 510; *y = 452; *w = 260; *h = 56;
}
static void over_menu_rect(int *x, int *y, int *w, int *h) {
    *x = 796; /* inside the panel, right of the again button */
    *y = 452;
    *w = 124;
    *h = 56;
}

static int in_rect(int px, int py, int x, int y, int w, int h) {
    return px >= x && px < x + w && py >= y && py < y + h;
}

/* ------------------------------------------------------------------ */
/* Game setup                                                         */
/* ------------------------------------------------------------------ */

static void build_deck(Duel *d, DuelSide *s) {
    int n = 0, i, k;
    memset(s, 0, sizeof(*s));
    for (i = 0; i < DUEL_DEFS; i++)
        for (k = 0; k < g_defs[i].count; k++)
            s->deck[n++] = i;
    s->deck_n = n;
    shuffle_ints(d, s->deck, n);
}

static DuelSide *side_ptr(Duel *d, int enemy) {
    return enemy ? &d->enemy : &d->player;
}

static void draw_cards(Duel *d, DuelSide *s, int enemy, int n) {
    int i;
    for (i = 0; i < n; i++) {
        float ax, ay;
        avatar_pos(enemy, &ax, &ay);
        if (s->hand_n >= DUEL_HAND_MAX) {
            log_add(d, "%s: рука полна, карта сгорела.", enemy ? "Противник" : "Вы");
            continue;
        }
        if (s->deck_n <= 0) {
            if (s->discard_n <= 0) {
                s->hp -= 1;
                floater(d, ax, ay - 60.0f, "-1", 0xFF8A7Au);
                log_add(d, "%s: усталость, -1 HP.", enemy ? "Противник" : "Вы");
                continue;
            }
            memcpy(s->deck, s->discard, sizeof(int) * (size_t)s->discard_n);
            s->deck_n = s->discard_n;
            s->discard_n = 0;
            shuffle_ints(d, s->deck, s->deck_n);
            log_add(d, "%s: колода перемешана из сброса.", enemy ? "Противник" : "Вы");
        }
        s->hand[s->hand_n++] = s->deck[--s->deck_n];
        sfx_on(d, DSFX_DRAW);
    }
}

static void start_turn(Duel *d, DuelSide *s, int enemy) {
    s->max_mana = s->max_mana + 1 > 10 ? 10 : s->max_mana + 1;
    s->mana = s->max_mana;
    s->shield = 0;
    s->attack_bonus = 0;
    draw_cards(d, s, enemy, 1);
}

static void start_game(Duel *d, int diff) {
    int e_hp = diff == DUEL_EASY ? 25 : (diff == DUEL_HARD ? 35 : 30);
    d->difficulty = diff;
    build_deck(d, &d->player);
    build_deck(d, &d->enemy);
    d->player.max_hp = 30; d->player.hp = 30;
    d->enemy.max_hp = e_hp; d->enemy.hp = e_hp;
    memset(d->log_lines, 0, sizeof(d->log_lines));
    d->log_n = 0;
    d->turn = 1;
    d->stats_played = 0;
    d->stats_dealt = 0;
    d->reveal_def = -1;
    d->fly_active = 0;
    d->seq_step = 0;
    d->winner = -1;
    d->over_t = 0.0f;
    draw_cards(d, &d->player, 0, 4);
    draw_cards(d, &d->enemy, 1, 4);
    start_turn(d, &d->player, 0);
    log_add(d, "Дуэль началась! Сложность: %s.",
            diff == DUEL_EASY ? "Легко" : (diff == DUEL_HARD ? "Сложно" : "Нормально"));
    d->phase = DUEL_PLAYER;
    set_banner(d, "Ваш ход");
    sfx_on(d, DSFX_TURN);
}

static int check_win(Duel *d) {
    if (d->phase == DUEL_OVER) return 1;
    if (d->enemy.hp <= 0) {
        d->winner = 0;
        d->phase = DUEL_OVER;
        d->over_t = 0.9f;
        set_banner(d, "Победа!");
        sfx_on(d, DSFX_WIN);
        return 1;
    }
    if (d->player.hp <= 0) {
        d->winner = 1;
        d->phase = DUEL_OVER;
        d->over_t = 0.9f;
        set_banner(d, "Поражение");
        sfx_on(d, DSFX_LOSE);
        return 1;
    }
    return 0;
}

/* ------------------------------------------------------------------ */
/* Card play                                                          */
/* ------------------------------------------------------------------ */

static int animating(const Duel *d) {
    return d->fly_active || d->reveal_def >= 0;
}

static void apply_card(Duel *d, DuelSide *s, int enemy, const DuelCardDef *card) {
    DuelSide *foe = side_ptr(d, !enemy);
    float ax, ay, fx, fy;
    char tmp[32];
    avatar_pos(enemy, &ax, &ay);
    avatar_pos(!enemy, &fx, &fy);
    if (card->buff) {
        s->attack_bonus += card->buff;
        log_add(d, "%s: %s (+%d к урону атак).", enemy ? "Противник" : "Вы",
                card->name, card->buff);
        sfx_on(d, DSFX_BUFF);
        burst(d, ax, ay, 0xFFD166u, 12);
        snprintf(tmp, sizeof(tmp), "+%d К УРОНУ", card->buff);
        floater(d, ax, ay - 62.0f, tmp, 0xFFD166u);
    }
    if (card->shield) {
        s->shield += card->shield;
        log_add(d, "%s: %s (+%d щита).", enemy ? "Противник" : "Вы",
                card->name, card->shield);
        sfx_on(d, DSFX_SHIELD);
        burst(d, ax, ay, 0x5CC8FFu, 12);
        snprintf(tmp, sizeof(tmp), "+%d ЩИТА", card->shield);
        floater(d, ax, ay - 62.0f, tmp, 0x9FDCFFu);
    }
    if (card->heal) {
        int before = s->hp;
        int got;
        s->hp += card->heal;
        if (s->hp > s->max_hp) s->hp = s->max_hp;
        got = s->hp - before;
        if (got > 0) {
            snprintf(tmp, sizeof(tmp), "+%d HP", got);
            floater(d, ax, ay - 62.0f, tmp, 0x7BE0A3u);
            log_add(d, "%s: %s (+%d HP).", enemy ? "Противник" : "Вы", card->name, got);
        }
        sfx_on(d, DSFX_HEAL);
        burst(d, ax, ay, 0x5EEAD4u, 12);
    }
    if (card->mana) {
        s->mana += card->mana;
        log_add(d, "%s: %s (+%d маны).", enemy ? "Противник" : "Вы", card->name, card->mana);
        sfx_on(d, DSFX_MANA);
        burst(d, ax, ay, 0xC084FCu, 10);
        snprintf(tmp, sizeof(tmp), "+%d МАНЫ", card->mana);
        floater(d, ax, ay - 62.0f, tmp, 0xD3B8FFu);
    }
    if (card->draw) {
        draw_cards(d, s, enemy, card->draw);
        log_add(d, "%s: %s (добор %d).", enemy ? "Противник" : "Вы", card->name, card->draw);
        sfx_on(d, DSFX_DRAW);
    }
    if (card->dmg) {
        int total = card->dmg + s->attack_bonus;
        int rest = total;
        if (enemy) d->lunge_enemy_t = 0.45f; else d->lunge_player_t = 0.45f;
        log_add(d, "%s: %s — %d урона!", enemy ? "Противник" : "Вы", card->name, total);
        if (foe->shield > 0) {
            int absorbed = foe->shield < rest ? foe->shield : rest;
            foe->shield -= absorbed;
            rest -= absorbed;
            snprintf(tmp, sizeof(tmp), "-%d ЩИТ", absorbed);
            floater(d, fx, fy - 62.0f, tmp, 0x9FDCFFu);
            sfx_on(d, DSFX_SHIELD_HIT);
            burst(d, fx, fy, 0x5CC8FFu, 8);
        }
        if (rest > 0) {
            foe->hp -= rest;
            snprintf(tmp, sizeof(tmp), "-%d", rest);
            floater(d, fx, fy - 62.0f, tmp, 0xFF8A7Au);
            if (enemy) d->shake_player_t = 0.4f; else d->shake_enemy_t = 0.4f;
            sfx_on(d, DSFX_HIT);
            burst(d, fx, fy, rest >= 7 ? 0xFFB020u : 0xFF6B6Bu, rest >= 7 ? 18 : 12);
            if (!enemy) d->stats_dealt += rest;
        }
    }
}

static void finish_card(Duel *d) {
    DuelSide *s = side_ptr(d, d->pending_side);
    if (d->pending_def >= 0 && s->discard_n < DUEL_DECK_MAX)
        s->discard[s->discard_n++] = d->pending_def;
    d->reveal_def = -1;
    d->pending_def = -1;
    if (check_win(d)) return;
    if (d->pending_side == 1 && d->phase == DUEL_ENEMY) {
        d->seq_step = 2;
        d->phase_t = 0.25f;
    }
}

static void start_play(Duel *d, int enemy, int idx) {
    DuelSide *s = side_ptr(d, enemy);
    int def, i;
    int rx = 0, ry = 0, rw = 0, rh = 0;
    if (idx < 0 || idx >= s->hand_n) return;
    def = s->hand[idx];
    if (g_defs[def].cost > s->mana) return;
    if (!enemy) {
        duel_card_rect(d, idx, &rx, &ry, &rw, &rh);
        d->stats_played++;
    } else {
        rx = d->fw - 160; ry = 30; rw = CARD_W; rh = CARD_H;
    }
    for (i = idx; i + 1 < s->hand_n; i++) s->hand[i] = s->hand[i + 1];
    s->hand_n--;
    s->mana -= g_defs[def].cost;
    d->pending_def = def;
    d->pending_side = enemy;
    d->pending_applied = 0;
    d->fly_x0 = (float)rx; d->fly_y0 = (float)ry;
    {
        int sx, sy, sw, sh;
        slot_rect(&sx, &sy, &sw, &sh);
        d->fly_x1 = (float)(sx + (sw - CARD_W) / 2);
        d->fly_y1 = (float)(sy + (sh - CARD_H) / 2);
    }
    d->fly_from_enemy = enemy;
    d->fly_t = 0.0f;
    d->fly_active = 1;
    d->reveal_def = -1;
    sfx_on(d, DSFX_PLAY);
}

static int ai_pick(Duel *d) {
    DuelSide *e = &d->enemy, *p = &d->player;
    int i, best = -1, best_cost = -1;
    if (d->difficulty == DUEL_EASY) {
        int playable[DUEL_HAND_MAX], n = 0;
        for (i = 0; i < e->hand_n; i++)
            if (g_defs[e->hand[i]].cost <= e->mana) playable[n++] = i;
        if (!n) return -1;
        return playable[rng_range(d, n)];
    }
    /* lethal */
    for (i = 0; i < e->hand_n; i++) {
        const DuelCardDef *c = &g_defs[e->hand[i]];
        if (c->cost <= e->mana && c->dmg &&
            c->dmg + e->attack_bonus >= p->hp + p->shield) return i;
    }
    if (e->hp <= 12) {
        for (i = 0; i < e->hand_n; i++)
            if (g_defs[e->hand[i]].cost <= e->mana && g_defs[e->hand[i]].heal) return i;
    }
    if (e->mana <= 2) {
        for (i = 0; i < e->hand_n; i++) {
            const DuelCardDef *c = &g_defs[e->hand[i]];
            if (c->cost <= e->mana && (c->mana || c->draw)) return i;
        }
    }
    /* buff before the biggest affordable attack */
    {
        int buff_idx = -1;
        for (i = 0; i < e->hand_n; i++) {
            const DuelCardDef *c = &g_defs[e->hand[i]];
            if (c->cost <= e->mana && c->buff) { buff_idx = i; break; }
        }
        for (i = 0; i < e->hand_n; i++) {
            const DuelCardDef *c = &g_defs[e->hand[i]];
            if (c->cost <= e->mana && c->dmg && c->cost > best_cost) {
                best_cost = c->cost; best = i;
            }
        }
        if (buff_idx >= 0 && best >= 0 &&
            g_defs[e->hand[buff_idx]].cost + g_defs[e->hand[best]].cost <= e->mana)
            return buff_idx;
        if (best >= 0) return best;
    }
    if (e->hp <= 18) {
        int best_sh = -1;
        for (i = 0; i < e->hand_n; i++) {
            const DuelCardDef *c = &g_defs[e->hand[i]];
            if (c->cost <= e->mana && c->shield > best_sh) {
                best_sh = c->shield; best = i;
            }
        }
        if (best >= 0 && best_sh > 0) return best;
    }
    for (i = 0; i < e->hand_n; i++) {
        const DuelCardDef *c = &g_defs[e->hand[i]];
        if (c->cost <= e->mana && (c->mana || c->draw)) return i;
    }
    for (i = 0; i < e->hand_n; i++)
        if (g_defs[e->hand[i]].cost <= e->mana) return i;
    return -1;
}

static void end_player_turn(Duel *d) {
    if (d->phase != DUEL_PLAYER || animating(d)) return;
    d->phase = DUEL_ENEMY;
    d->seq_step = 0;
    d->phase_t = 0.7f;
    set_banner(d, "Ход противника");
    sfx_on(d, DSFX_TURN);
}

static void end_enemy_turn(Duel *d) {
    d->turn++;
    start_turn(d, &d->player, 0);
    if (check_win(d)) return; /* fatigue could end it */
    d->phase = DUEL_PLAYER;
    set_banner(d, "Ваш ход");
    sfx_on(d, DSFX_TURN);
}

/* ------------------------------------------------------------------ */
/* Public API                                                         */
/* ------------------------------------------------------------------ */

void duel_init(Duel *d, uint32_t *fb, int fw, int fh) {
    memset(d, 0, sizeof(*d));
    d->fb = fb;
    d->fw = fw;
    d->fh = fh;
    d->rng = 0x9E3779B9u;
    d->phase = DUEL_MENU;
    d->difficulty = DUEL_NORMAL;
    d->hover_card = -1;
    d->reveal_def = -1;
    d->pending_def = -1;
    d->winner = -1;
    build_deck(d, &d->player);
    build_deck(d, &d->enemy);
    d->player.max_hp = 30; d->player.hp = 30;
    d->enemy.max_hp = 30; d->enemy.hp = 30;
    log_add(d, "Нажмите «Начать дуэль».");
}

void duel_frame(Duel *d, float dt) {
    int i;
    if (dt <= 0.0f) dt = 1.0f / 60.0f;
    if (dt > 0.05f) dt = 0.05f;
    d->time += dt;

    if (d->banner_t > 0.0f) d->banner_t -= dt;
    if (d->shake_enemy_t > 0.0f) d->shake_enemy_t -= dt;
    if (d->shake_player_t > 0.0f) d->shake_player_t -= dt;
    if (d->lunge_enemy_t > 0.0f) d->lunge_enemy_t -= dt;
    if (d->lunge_player_t > 0.0f) d->lunge_player_t -= dt;
    if (d->deny_t > 0.0f) d->deny_t -= dt;
    if (d->phase == DUEL_OVER && d->over_t > 0.0f) d->over_t -= dt;

    for (i = 0; i < DUEL_PARTS; i++) {
        DuelParticle *p = &d->parts[i];
        if (p->life <= 0.0f) continue;
        p->life -= dt;
        p->x += p->vx * dt;
        p->y += p->vy * dt;
        p->vy += 260.0f * dt;
    }
    for (i = 0; i < DUEL_FLOATS; i++) {
        DuelFloater *f = &d->floats[i];
        if (f->dur > 0.0f) f->t += dt;
    }

    /* Card flight -> apply -> reveal -> finish. */
    if (d->fly_active) {
        d->fly_t += dt / 0.48f;
        if (d->fly_t >= 1.0f) {
            d->fly_t = 1.0f;
            d->fly_active = 0;
            d->reveal_def = d->pending_def;
            d->reveal_t = 0.55f;
            if (!d->pending_applied) {
                apply_card(d, side_ptr(d, d->pending_side), d->pending_side,
                           &g_defs[d->pending_def]);
                d->pending_applied = 1;
            }
        }
    } else if (d->reveal_def >= 0) {
        d->reveal_t -= dt;
        if (d->reveal_t <= 0.0f) finish_card(d);
    }

    /* Enemy turn sequencer. */
    if (d->phase == DUEL_ENEMY && !animating(d)) {
        d->phase_t -= dt;
        if (d->phase_t <= 0.0f) {
            if (d->seq_step == 0) {
                start_turn(d, &d->enemy, 1);
                if (!check_win(d)) {
                    d->seq_step = 1;
                    d->phase_t = 0.45f;
                }
            } else if (d->seq_step == 1) {
                int idx = ai_pick(d);
                if (idx < 0) {
                    d->seq_step = 0;
                    end_enemy_turn(d);
                } else {
                    start_play(d, 1, idx);
                }
            } else {
                d->seq_step = 1;
                d->phase_t = 0.25f;
            }
        }
    }
}

void duel_mouse_move(Duel *d, int x, int y) {
    int i;
    d->mouse_x = x;
    d->mouse_y = y;
    d->hover_card = -1;
    if (d->phase != DUEL_PLAYER) return;
    for (i = 0; i < d->player.hand_n; i++) {
        int rx, ry, rw, rh;
        duel_card_rect(d, i, &rx, &ry, &rw, &rh);
        if (in_rect(x, y, rx, ry, rw, rh)) { d->hover_card = i; break; }
    }
}

static void try_play_card(Duel *d, int idx) {
    DuelSide *p = &d->player;
    if (d->phase != DUEL_PLAYER || animating(d)) return;
    if (idx < 0 || idx >= p->hand_n) return;
    if (g_defs[p->hand[idx]].cost > p->mana) {
        d->deny_idx = idx;
        d->deny_t = 0.3f;
        sfx_on(d, DSFX_DENY);
        return;
    }
    start_play(d, 0, idx);
}

void duel_mouse_down(Duel *d, int x, int y) {
    int rx, ry, rw, rh, i;
    d->mouse_x = x; d->mouse_y = y;
    if (d->phase == DUEL_MENU) {
        for (i = 0; i < 3; i++) {
            menu_diff_rect(i, &rx, &ry, &rw, &rh);
            if (in_rect(x, y, rx, ry, rw, rh)) {
                d->difficulty = i;
                sfx_on(d, DSFX_TURN);
                return;
            }
        }
        duel_start_rect(d, &rx, &ry, &rw, &rh);
        if (in_rect(x, y, rx, ry, rw, rh)) start_game(d, d->difficulty);
        return;
    }
    if (d->phase == DUEL_OVER) {
        if (d->over_t > 0.0f) return;
        over_again_rect(&rx, &ry, &rw, &rh);
        if (in_rect(x, y, rx, ry, rw, rh)) { start_game(d, d->difficulty); return; }
        over_menu_rect(&rx, &ry, &rw, &rh);
        if (in_rect(x, y, rx, ry, rw, rh)) {
            d->phase = DUEL_MENU;
            d->winner = -1;
        }
        return;
    }
    if (d->phase != DUEL_PLAYER) return;
    end_turn_rect(d, &rx, &ry, &rw, &rh);
    if (in_rect(x, y, rx, ry, rw, rh)) { end_player_turn(d); return; }
    surrender_rect(d, &rx, &ry, &rw, &rh);
    if (in_rect(x, y, rx, ry, rw, rh)) {
        d->winner = 1;
        d->phase = DUEL_OVER;
        d->over_t = 0.9f;
        set_banner(d, "Поражение");
        sfx_on(d, DSFX_LOSE);
        return;
    }
    for (i = 0; i < d->player.hand_n; i++) {
        duel_card_rect(d, i, &rx, &ry, &rw, &rh);
        if (in_rect(x, y, rx, ry, rw, rh)) { try_play_card(d, i); return; }
    }
}

void duel_key_num(Duel *d, int idx) {
    try_play_card(d, idx);
}

void duel_key_end_turn(Duel *d) {
    end_player_turn(d);
}

void duel_key_confirm(Duel *d) {
    if (d->phase == DUEL_MENU) start_game(d, d->difficulty);
    else if (d->phase == DUEL_OVER && d->over_t <= 0.0f) start_game(d, d->difficulty);
}

int duel_take_sfx(Duel *d) {
    int m = d->sfx_mask;
    d->sfx_mask = 0;
    return m;
}

int duel_phase(const Duel *d) { return d->phase; }
int duel_hand_count(const Duel *d) { return d->player.hand_n; }
int duel_player_mana(const Duel *d) { return d->player.mana; }

int duel_card_cost(const Duel *d, int idx) {
    if (idx < 0 || idx >= d->player.hand_n) return 99;
    return g_defs[d->player.hand[idx]].cost;
}

/* ------------------------------------------------------------------ */
/* Renderer                                                           */
/* ------------------------------------------------------------------ */

static void draw_gem(Duel *d, float cx, float cy, float s, int state, uint32_t col) {
    float pts[8] = {cx, cy - s, cx + s * 0.8f, cy, cx, cy + s, cx - s * 0.8f, cy};
    if (state == 2) {
        float inner[8] = {cx, cy - s * 0.55f, cx + s * 0.44f, cy,
                          cx, cy + s * 0.55f, cx - s * 0.44f, cy};
        fill_poly(d, pts, 4, shade_col(col, 0.35f));
        fill_poly(d, inner, 4, col);
    } else if (state == 1) {
        fill_poly(d, pts, 4, shade_col(col, 0.35f));
    } else {
        fill_poly(d, pts, 4, mix_col(col, 0x0D1322u, 0.75f));
    }
}

static void draw_dragon(Duel *d, float cx, float cy, float r) {
    float ox = 0.0f, oy = 0.0f;
    if (d->shake_enemy_t > 0.0f) ox = sinf(d->time * 60.0f) * 4.0f * d->shake_enemy_t;
    if (d->lunge_enemy_t > 0.0f) oy = 14.0f * sinf(d->lunge_enemy_t / 0.45f * 3.14159f);
    cx += ox; cy += oy;
    /* horns */
    fill_tri(d, cx - r * 0.62f, cy - r * 0.55f, cx - r * 0.30f, cy - r * 0.55f,
             cx - r * 0.78f, cy - r * 1.05f, 0xFFD166u);
    fill_tri(d, cx + r * 0.62f, cy - r * 0.55f, cx + r * 0.30f, cy - r * 0.55f,
             cx + r * 0.78f, cy - r * 1.05f, 0xFFD166u);
    fill_circle(d, cx, cy, r, 0xB03A2Eu);
    fill_circle(d, cx, cy + r * 0.45f, r * 0.55f, 0xD98868u);
    /* eyes */
    fill_circle(d, cx - r * 0.34f, cy - r * 0.12f, r * 0.17f, 0xFFDD44u);
    fill_circle(d, cx + r * 0.34f, cy - r * 0.12f, r * 0.17f, 0xFFDD44u);
    fill_rect(d, (int)(cx - r * 0.36f), (int)(cy - r * 0.24f), 3, (int)(r * 0.24f), 0x1A0D08u);
    fill_rect(d, (int)(cx + r * 0.32f), (int)(cy - r * 0.24f), 3, (int)(r * 0.24f), 0x1A0D08u);
    /* nostrils + teeth */
    fill_circle(d, cx - r * 0.16f, cy + r * 0.30f, r * 0.06f, 0x7A2318u);
    fill_circle(d, cx + r * 0.16f, cy + r * 0.30f, r * 0.06f, 0x7A2318u);
    thick_line(d, cx - r * 0.4f, cy + r * 0.48f, cx + r * 0.4f, cy + r * 0.48f,
               r * 0.07f, 0x7A2318u);
    fill_tri(d, cx - r * 0.34f, cy + r * 0.48f, cx - r * 0.24f, cy + r * 0.48f,
             cx - r * 0.29f, cy + r * 0.66f, 0xFFFFFFu);
    fill_tri(d, cx - r * 0.05f, cy + r * 0.48f, cx + r * 0.05f, cy + r * 0.48f,
             cx, cy + r * 0.68f, 0xFFFFFFu);
    fill_tri(d, cx + r * 0.24f, cy + r * 0.48f, cx + r * 0.34f, cy + r * 0.48f,
             cx + r * 0.29f, cy + r * 0.66f, 0xFFFFFFu);
}


static void draw_icon(Duel *d, int icon, float cx, float cy, float s) {
    float u = s * 0.5f;
    int i;
    switch (icon) {
    case DICON_BOLT: {
        float pts[14] = {cx + 0.12f*u, cy - u, cx + 0.62f*u, cy - u, cx + 0.28f*u, cy - 0.12f*u,
                         cx + 0.68f*u, cy - 0.12f*u, cx - 0.18f*u, cy + u, cx - 0.02f*u, cy + 0.12f*u,
                         cx - 0.42f*u, cy + 0.12f*u};
        fill_poly(d, pts, 7, 0xFFD166u);
        break;
    }
    case DICON_SWORD:
        thick_line(d, cx - 0.7f*u, cy + 0.7f*u, cx + 0.55f*u, cy - 0.55f*u, u * 0.22f, 0xD7DEE8u);
        thick_line(d, cx - 0.15f*u, cy + 0.15f*u, cx + 0.35f*u, cy - 0.35f*u, u * 0.30f, 0xFFFFFFu);
        thick_line(d, cx - 0.1f*u, cy + 0.45f*u, cx + 0.45f*u, cy - 0.1f*u, u * 0.16f, 0xFFD166u);
        thick_line(d, cx + 0.45f*u, cy - 0.1f*u, cx - 0.1f*u, cy + 0.45f*u, u * 0.16f, 0xFFD166u);
        thick_line(d, cx - 0.45f*u, cy + 0.45f*u, cx - 0.75f*u, cy + 0.75f*u, u * 0.20f, 0x8A6544u);
        break;
    case DICON_FLAME:
        fill_circle(d, cx, cy + u * 0.25f, u * 0.62f, 0xE8542Fu);
        fill_circle(d, cx - u * 0.3f, cy, u * 0.4f, 0xF07B2Du);
        fill_circle(d, cx + u * 0.3f, cy - u * 0.1f, u * 0.42f, 0xE8542Fu);
        fill_circle(d, cx, cy - u * 0.35f, u * 0.34f, 0xF59B23u);
        fill_circle(d, cx, cy + u * 0.3f, u * 0.34f, 0xFFD166u);
        break;
    case DICON_FROST:
        for (i = 0; i < 6; i++) {
            float a = (float)i * 1.0472f;
            thick_line(d, cx, cy, cx + cosf(a) * u * 0.85f, cy + sinf(a) * u * 0.85f,
                       u * 0.12f, 0x9FDCFFu);
        }
        fill_circle(d, cx, cy, u * 0.16f, 0xFFFFFFu);
        break;
    case DICON_STORM:
        fill_circle(d, cx - u * 0.4f, cy - u * 0.2f, u * 0.42f, 0xAAB6CCu);
        fill_circle(d, cx + u * 0.1f, cy - u * 0.45f, u * 0.5f, 0xBCC8D9u);
        fill_circle(d, cx + u * 0.5f, cy - u * 0.15f, u * 0.38f, 0xAAB6CCu);
        fill_rect(d, (int)(cx - u * 0.75f), (int)(cy - u * 0.25f), (int)(u * 1.6f), (int)(u * 0.5f), 0xAAB6CCu);
        thick_line(d, cx + u * 0.15f, cy + u * 0.25f, cx - u * 0.1f, cy + u * 0.55f, u * 0.18f, 0xFFD166u);
        thick_line(d, cx - u * 0.1f, cy + u * 0.55f, cx + u * 0.25f, cy + u * 0.55f, u * 0.18f, 0xFFD166u);
        thick_line(d, cx + u * 0.25f, cy + u * 0.55f, cx - u * 0.05f, cy + u * 0.95f, u * 0.18f, 0xFFD166u);
        break;
    case DICON_SKULL:
        fill_circle(d, cx, cy - u * 0.1f, u * 0.62f, 0xEDE6DAu);
        fill_rect(d, (int)(cx - u * 0.34f), (int)(cy + u * 0.3f), (int)(u * 0.68f), (int)(u * 0.42f), 0xEDE6DAu);
        fill_circle(d, cx - u * 0.28f, cy - u * 0.05f, u * 0.18f, 0x14181Fu);
        fill_circle(d, cx + u * 0.28f, cy - u * 0.05f, u * 0.18f, 0x14181Fu);
        fill_tri(d, cx, cy + u * 0.18f, cx - u * 0.12f, cy + u * 0.42f, cx + u * 0.12f, cy + u * 0.42f, 0x14181Fu);
        for (i = -1; i <= 1; i++)
            fill_rect(d, (int)(cx + i * u * 0.26f - u * 0.04f), (int)(cy + u * 0.48f),
                      (int)(u * 0.08f), (int)(u * 0.2f), 0x14181Fu);
        break;
    case DICON_SHIELD: {
        float pts[10] = {cx - u * 0.7f, cy - u * 0.8f, cx + u * 0.7f, cy - u * 0.8f,
                         cx + u * 0.7f, cy + u * 0.15f, cx, cy + u * 0.95f, cx - u * 0.7f, cy + u * 0.15f};
        float inner[10] = {cx - u * 0.5f, cy - u * 0.6f, cx + u * 0.5f, cy - u * 0.6f,
                           cx + u * 0.5f, cy + u * 0.1f, cx, cy + u * 0.68f, cx - u * 0.5f, cy + u * 0.1f};
        fill_poly(d, pts, 5, 0xD7DEE8u);
        fill_poly(d, inner, 5, 0x2E7FC2u);
        fill_rect(d, (int)(cx - u * 0.09f), (int)(cy - u * 0.45f), (int)(u * 0.18f), (int)(u * 0.9f), 0xD7DEE8u);
        fill_rect(d, (int)(cx - u * 0.32f), (int)(cy - u * 0.18f), (int)(u * 0.64f), (int)(u * 0.18f), 0xD7DEE8u);
        break;
    }
    case DICON_WALL:
        fill_rect(d, (int)(cx - u * 0.8f), (int)(cy - u * 0.7f), (int)(u * 1.6f), (int)(u * 0.42f), 0x9FDCFFu);
        fill_rect(d, (int)(cx - u * 0.8f), (int)(cy - u * 0.24f), (int)(u * 0.75f), (int)(u * 0.42f), 0x7CCBFFu);
        fill_rect(d, (int)(cx - u * 0.0f), (int)(cy - u * 0.24f), (int)(u * 0.8f), (int)(u * 0.42f), 0x9FDCFFu);
        fill_rect(d, (int)(cx - u * 0.8f), (int)(cy + u * 0.22f), (int)(u * 1.6f), (int)(u * 0.42f), 0x7CCBFFu);
        fill_rect(d, (int)(cx - u * 0.8f), (int)(cy + u * 0.68f), (int)(u * 1.6f), (int)(u * 0.3f), 0x9FDCFFu);
        break;
    case DICON_HEART:
        fill_circle(d, cx - u * 0.32f, cy - u * 0.22f, u * 0.38f, 0x3ECF6Fu);
        fill_circle(d, cx + u * 0.32f, cy - u * 0.22f, u * 0.38f, 0x3ECF6Fu);
        fill_tri(d, cx - u * 0.66f, cy - u * 0.05f, cx + u * 0.66f, cy - u * 0.05f, cx, cy + u * 0.85f, 0x3ECF6Fu);
        fill_circle(d, cx - u * 0.3f, cy - u * 0.32f, u * 0.12f, 0xBFF5D9u);
        break;
    case DICON_SPARKLE: {
        float vert[8] = {cx, cy - u, cx + u * 0.26f, cy, cx, cy + u, cx - u * 0.26f, cy};
        float horiz[8] = {cx - u, cy, cx, cy - u * 0.26f, cx + u, cy, cx, cy + u * 0.26f};
        fill_poly(d, vert, 4, 0xFFD166u);
        fill_poly(d, horiz, 4, 0xFFD166u);
        fill_circle(d, cx + u * 0.85f, cy - u * 0.6f, u * 0.1f, 0xFFE9A8u);
        fill_circle(d, cx - u * 0.8f, cy + u * 0.5f, u * 0.09f, 0xFFE9A8u);
        break;
    }
    case DICON_CRYSTAL: {
        float pts[8] = {cx, cy - u * 0.95f, cx + u * 0.55f, cy - u * 0.1f, cx, cy + u * 0.95f,
                        cx - u * 0.55f, cy - u * 0.1f};
        float top[6] = {cx, cy - u * 0.95f, cx + u * 0.55f, cy - u * 0.1f, cx - u * 0.55f, cy - u * 0.1f};
        fill_poly(d, pts, 4, 0x8B5CF6u);
        fill_poly(d, top, 3, 0xC4B5FDu);
        thick_line(d, cx, cy - u * 0.95f, cx, cy + u * 0.95f, u * 0.07f, 0xE9E2FFu);
        break;
    }
    case DICON_SCROLL:
        fill_rect(d, (int)(cx - u * 0.65f), (int)(cy - u * 0.55f), (int)(u * 1.3f), (int)(u * 1.1f), 0xE8D9AEu);
        fill_rect(d, (int)(cx - u * 0.75f), (int)(cy - u * 0.7f), (int)(u * 0.22f), (int)(u * 1.4f), 0xC9B37Eu);
        fill_rect(d, (int)(cx + u * 0.53f), (int)(cy - u * 0.7f), (int)(u * 0.22f), (int)(u * 1.4f), 0xC9B37Eu);
        fill_rect(d, (int)(cx - u * 0.4f), (int)(cy - u * 0.3f), (int)(u * 0.8f), (int)(u * 0.09f), 0x8A7653u);
        fill_rect(d, (int)(cx - u * 0.4f), (int)(cy + u * 0.02f), (int)(u * 0.8f), (int)(u * 0.09f), 0x8A7653u);
        fill_rect(d, (int)(cx - u * 0.4f), (int)(cy + u * 0.34f), (int)(u * 0.55f), (int)(u * 0.09f), 0x8A7653u);
        break;
    case DICON_CROSSSWORDS:
        thick_line(d, cx - u * 0.7f, cy - u * 0.7f, cx + u * 0.5f, cy + u * 0.5f, u * 0.2f, 0xD7DEE8u);
        thick_line(d, cx + u * 0.7f, cy - u * 0.7f, cx - u * 0.5f, cy + u * 0.5f, u * 0.2f, 0xB9C4D6u);
        thick_line(d, cx - u * 0.35f, cy + u * 0.75f, cx + u * 0.35f, cy + u * 0.75f, u * 0.16f, 0xFFD166u);
        fill_circle(d, cx, cy + u * 0.75f, u * 0.12f, 0xFFD166u);
        break;
    case DICON_STAR: {
        float pts[20];
        int k;
        for (k = 0; k < 10; k++) {
            float ang = -1.5708f + (float)k * 0.6283f;
            float rr = (k % 2 == 0) ? u : u * 0.45f;
            pts[2 * k] = cx + cosf(ang) * rr;
            pts[2 * k + 1] = cy + sinf(ang) * rr;
        }
        fill_poly(d, pts, 10, 0xFFD166u);
        fill_circle(d, cx, cy, u * 0.16f, 0xFFE9A8u);
        break;
    }
    default:
        fill_circle(d, cx, cy, u * 0.5f, 0xFFFFFFu);
        break;
    }
}

static void draw_wizard(Duel *d, float cx, float cy, float r) {
    float ox = 0.0f, oy = 0.0f;
    if (d->shake_player_t > 0.0f) ox = sinf(d->time * 60.0f) * 4.0f * d->shake_player_t;
    if (d->lunge_player_t > 0.0f) oy = -14.0f * sinf(d->lunge_player_t / 0.45f * 3.14159f);
    cx += ox; cy += oy;
    /* hat */
    fill_tri(d, cx - r * 0.85f, cy - r * 0.45f, cx + r * 0.85f, cy - r * 0.45f,
             cx + r * 0.25f, cy - r * 1.32f, 0x4A5FC9u);
    fill_rect(d, (int)(cx - r * 1.05f), (int)(cy - r * 0.55f), (int)(r * 2.1f), (int)(r * 0.22f), 0x3A4AB0u);
    /* face */
    fill_circle(d, cx, cy + r * 0.15f, r * 0.62f, 0xF2C49Bu);
    /* beard */
    fill_tri(d, cx - r * 0.45f, cy + r * 0.35f, cx + r * 0.45f, cy + r * 0.35f,
             cx, cy + r * 1.05f, 0xEDF2F7u);
    /* eyes */
    fill_circle(d, cx - r * 0.22f, cy + r * 0.12f, r * 0.07f, 0x1A2233u);
    fill_circle(d, cx + r * 0.22f, cy + r * 0.12f, r * 0.07f, 0x1A2233u);
    /* robe shoulders */
    fill_circle(d, cx, cy + r * 0.92f, r * 0.66f, 0x2E4A9Eu);
    fill_circle(d, cx, cy + r * 0.15f, r * 0.62f, 0xF2C49Bu);
    fill_tri(d, cx - r * 0.45f, cy + r * 0.35f, cx + r * 0.45f, cy + r * 0.35f,
             cx, cy + r * 1.05f, 0xEDF2F7u);
    fill_circle(d, cx - r * 0.22f, cy + r * 0.12f, r * 0.07f, 0x1A2233u);
    fill_circle(d, cx + r * 0.22f, cy + r * 0.12f, r * 0.07f, 0x1A2233u);
}

static void draw_card_face(Duel *d, const DuelCardDef *def, int x, int y, int w, int h,
                           int playable, int dimmed, int key_idx) {
    uint32_t top_c = g_class_bg[def->cls];
    uint32_t bot_c = shade_col(top_c, 0.55f);
    uint32_t border = g_class_border[def->cls];
    int j;
    if (dimmed) { top_c = shade_col(top_c, 0.55f); bot_c = shade_col(bot_c, 0.55f); }
    for (j = 0; j < h; j++) {
        uint32_t col = mix_col(top_c, bot_c, (float)j / (float)(h - 1));
        fill_rect(d, x, y + j, w, 1, col);
    }
    if (playable) {
        fill_rect_alpha(d, x - 4, y - 4, w + 8, 4, 0xFFD166u, 0.55f);
        fill_rect_alpha(d, x - 4, y + h, w + 8, 4, 0xFFD166u, 0.55f);
        fill_rect_alpha(d, x - 4, y, 4, h, 0xFFD166u, 0.55f);
        fill_rect_alpha(d, x + w, y, 4, h, 0xFFD166u, 0.55f);
    }
    rect_outline(d, x, y, w, h, border, 2);
    /* cost gem */
    fill_circle(d, (float)(x + 17), (float)(y + 17), 13.0f, 0x7C5CFFu);
    ring_circle(d, (float)(x + 17), (float)(y + 17), 13.0f, 2.0f, 0xB79CFFu);
    {
        char num[4];
        snprintf(num, sizeof(num), "%d", def->cost);
        draw_text_shadow(d, x + 17 - text_width(num, 1) / 2, y + 14, 1, num, 0xFFFFFFu);
    }
    draw_icon(d, def->icon, (float)(x + w / 2), (float)(y + 52), 40.0f);
    draw_text_shadow(d, x + w / 2 - text_width(def->name, 1) / 2, y + 84, 1, def->name, 0xEEF2FFu);
    /* effect text (single line, small) */
    draw_text_shadow(d, x + w / 2 - text_width(def->text, 1) / 2, y + 104, 1, def->text, 0x9AA7C7u);
    if (key_idx >= 0) {
        char num[4];
        int kx = x + w - 20, ky = y + h - 18;
        snprintf(num, sizeof(num), "%d", key_idx + 1);
        rect_outline(d, kx, ky, 14, 14, 0x5A6A8Du, 1);
        draw_text(d, kx + 4, ky + 2, 1, num, 0x9AA7C7u);
    }
}

static void wrap_text(Duel *d, const char *s, int x, int y, int max_w, int scale,
                      int line_h, uint32_t col) {
    const char *p = s;
    int yy = y;
    while (*p) {
        char line[160];
        int len = 0;
        line[0] = 0;
        while (*p) {
            const char *w0 = p;
            const char *q;
            char trial[160];
            int tl = 0, i, wl;
            while (*p && *p != ' ') p++;
            q = p;
            wl = (int)(q - w0);
            if (wl <= 0) break;
            if (len > 0) trial[tl++] = ' ';
            for (i = 0; i < len; i++) trial[tl++] = line[i];
            if (len > 0) { /* rebuild: line + space + word */ }
            tl = 0;
            for (i = 0; i < len; i++) trial[tl++] = line[i];
            if (len > 0) trial[tl++] = ' ';
            for (i = 0; i < wl; i++) trial[tl++] = w0[i];
            trial[tl] = 0;
            if (len > 0 && text_width(trial, scale) > max_w) {
                p = w0; /* leave the word for the next line */
                break;
            }
            memcpy(line, trial, (size_t)tl + 1);
            len = tl;
            if (*p == ' ') p++;
            else break;
        }
        draw_text_shadow(d, x, yy, scale, line, col);
        yy += line_h;
        while (*p == ' ') p++;
        if (yy > y + line_h * 14) break;
    }
}

static void draw_side_panel(Duel *d, int enemy) {
    DuelSide *s = side_ptr(d, enemy);
    int px = 24, pw = d->fw - 48;
    int py = enemy ? 14 : 346;
    int ph = 124;
    float ax, ay;
    int j;
    avatar_pos(enemy, &ax, &ay);
    /* panel bg */
    for (j = 0; j < ph; j++) {
        uint32_t col = mix_col(0x182238u, 0x101828u, (float)j / (float)(ph - 1));
        fill_rect(d, px, py + j, pw, 1, col);
    }
    rect_outline(d, px, py, pw, ph, 0x2A3550u, 2);
    /* avatar (with shield ring) */
    if (s->shield > 0) {
        float pulse = 0.5f + 0.5f * sinf(d->time * 3.0f);
        uint32_t ring_col = mix_col(0x2E7FC2u, 0x9FDCFFu, pulse);
        ring_circle(d, ax, ay, 56.0f, 4.0f, ring_col);
    }
    if (enemy) draw_dragon(d, ax, ay, 46.0f);
    else draw_wizard(d, ax, ay, 36.0f);
    /* name + badges */
    draw_text_shadow(d, 160, py + 14, 2, enemy ? "ДРАКОН ПУСТОТЫ" : "МАГ", 0xEEF2FFu);
    {
        int bx = 160 + text_width(enemy ? "ДРАКОН ПУСТОТЫ" : "МАГ", 2) + 14;
        char tmp[24];
        if (s->shield > 0) {
            snprintf(tmp, sizeof(tmp), "ЩИТ %d", s->shield);
            fill_rect(d, bx, py + 14, text_width(tmp, 1) + 16, 22, 0x0D1A28u);
            rect_outline(d, bx, py + 14, text_width(tmp, 1) + 16, 22, 0x2B5A7Au, 1);
            draw_text(d, bx + 8, py + 18, 1, tmp, 0x9FDCFFu);
            bx += text_width(tmp, 1) + 26;
        }
        if (s->attack_bonus != 0) {
            snprintf(tmp, sizeof(tmp), "АТК +%d", s->attack_bonus);
            fill_rect(d, bx, py + 14, text_width(tmp, 1) + 16, 22, 0x1A1408u);
            rect_outline(d, bx, py + 14, text_width(tmp, 1) + 16, 22, 0x7A5F2Bu, 1);
            draw_text(d, bx + 8, py + 18, 1, tmp, 0xFFD166u);
        }
    }
    /* HP bar */
    {
        int bw = 460, bh = 16;
        int bx = 160, by = py + 48;
        int fill = s->max_hp > 0 ? bw * s->hp / s->max_hp : 0;
        char tmp[32];
        if (fill < 0) fill = 0;
        fill_rect(d, bx, by, bw, bh, 0x0D1322u);
        for (j = 0; j < bh; j++) {
            uint32_t col = enemy ? mix_col(0xFF6B6Bu, 0xFFB020u, (float)j / (float)bh)
                                 : mix_col(0x2FBF8Fu, 0x7BE0A3u, (float)j / (float)bh);
            fill_rect(d, bx, by + j, fill, 1, col);
        }
        rect_outline(d, bx, by, bw, bh, 0x2A3550u, 1);
        snprintf(tmp, sizeof(tmp), "%d / %d HP", s->hp < 0 ? 0 : s->hp, s->max_hp);
        draw_text_shadow(d, bx, by + bh + 6, 1, tmp, 0x9AA7C7u);
    }
    /* mana gems */
    {
        int i;
        for (i = 0; i < 10; i++) {
            int st = i < s->mana ? 2 : (i < s->max_mana ? 1 : 0);
            draw_gem(d, 160.0f + (float)i * 22.0f, (float)(py + 104), 8.0f, st, 0x8B5CF6u);
        }
        if (enemy) {
            draw_text_shadow(d, 160 + 230, py + 98, 1, "мана", 0x9AA7C7u);
        }
    }
    /* chips right */
    {
        char tmp[64];
        int cx = d->fw - 300;
        snprintf(tmp, sizeof(tmp), "Колода: %d", s->deck_n);
        draw_text_shadow(d, cx, py + 16, 1, tmp, 0x9AA7C7u);
        snprintf(tmp, sizeof(tmp), "Сброс: %d", s->discard_n);
        draw_text_shadow(d, cx, py + 36, 1, tmp, 0x9AA7C7u);
        if (enemy) {
            snprintf(tmp, sizeof(tmp), "Карт в руке: %d", s->hand_n);
            draw_text_shadow(d, cx, py + 56, 1, tmp, 0x9AA7C7u);
        }
    }
}

static void draw_button(Duel *d, int x, int y, int w, int h, const char *label,
                        int primary, int pressed) {
    uint32_t fg = primary ? 0x231A02u : 0xEEF2FFu;
    int j;
    for (j = 0; j < h; j++) {
        uint32_t col = primary ? mix_col(0xFFE08Au, 0xFFC84Du, (float)j / (float)h)
                               : mix_col(0x1A2438u, 0x11182Cu, (float)j / (float)h);
        fill_rect(d, x, y + j, w, 1, col);
    }
    rect_outline(d, x, y, w, h, primary ? 0xFFD166u : 0x2A3550u, pressed ? 3 : 2);
    if (pressed)
        fill_rect_alpha(d, x, y, w, h, 0xFFFFFFu, 0.12f);
    draw_text_shadow(d, x + (w - text_width(label, 1)) / 2, y + (h - 10) / 2, 1, label, fg);
}

void duel_render(Duel *d) {
    int x, y, i;
    if (!d->fb || d->fw <= 0 || d->fh <= 0) return;

    /* background gradient */
    for (y = 0; y < d->fh; y++) {
        uint32_t col = mix_col(0x16203Au, 0x0B0F1Au, (float)y / (float)(d->fh - 1));
        for (x = 0; x < d->fw; x++) put_px(d, x, y, col);
    }

    draw_side_panel(d, 1);

    /* center: played slot + log */
    {
        int sx, sy, sw, sh;
        slot_rect(&sx, &sy, &sw, &sh);
        if (d->reveal_def >= 0 && !d->fly_active) {
            draw_card_face(d, &g_defs[d->reveal_def],
                           sx + (sw - CARD_W) / 2, sy + (sh - CARD_H) / 2,
                           CARD_W, CARD_H, 0, 0, -1);
        } else {
            int j;
            /* dashed border */
            for (j = 0; j < sw; j += 12) {
                fill_rect(d, sx + j, sy, 7, 2, 0x2A3550u);
                fill_rect(d, sx + j, sy + sh - 2, 7, 2, 0x2A3550u);
            }
            for (j = 0; j < sh; j += 12) {
                fill_rect(d, sx, sy + j, 2, 7, 0x2A3550u);
                fill_rect(d, sx + sw - 2, sy + j, 2, 7, 0x2A3550u);
            }
            fill_rect(d, sx + (sw - CARD_W) / 2, sy + (sh - CARD_H) / 2,
                      CARD_W, CARD_H, 0x0D1322u);
            rect_outline(d, sx + (sw - CARD_W) / 2, sy + (sh - CARD_H) / 2,
                         CARD_W, CARD_H, 0x2A3550u, 2);
        }
        /* "?" in the empty slot */
        if (d->reveal_def < 0 && !d->fly_active) {
            draw_text_shadow(d, sx + sw / 2 - text_width("?", 4) / 2,
                             sy + sh / 2 - 20, 4, "?", 0x9AA7C7u);
        }
        /* log box */
        {
            int lx = 486, ly = 168, lw = d->fw - 486 - 24, lh = 198;
            int j;
            for (j = 0; j < lh; j++) {
                uint32_t col = mix_col(0x111A2Eu, 0x0D1322u, (float)j / (float)lh);
                fill_rect(d, lx, ly + j, lw, 1, col);
            }
            rect_outline(d, lx, ly, lw, lh, 0x2A3550u, 2);
            draw_text_shadow(d, lx + 14, ly + 10, 1, "ЖУРНАЛ ДУЭЛИ", 0x9AA7C7u);
            for (i = 0; i < d->log_n; i++) {
                uint32_t col = i == 0 ? 0xEEF2FFu : 0x9AA7C7u;
                draw_text_shadow(d, lx + 14, ly + 34 + i * 20, 1, d->log_lines[i], col);
                if (i + 1 < d->log_n)
                    fill_rect(d, lx + 14, ly + 52 + i * 20, lw - 28, 1, 0x2A3550u);
            }
        }
    }

    draw_side_panel(d, 0);

    /* hand header */
    {
        char tmp[32];
        int ex, ey, ew, eh, sx2, sy2, sw2, sh2;
        snprintf(tmp, sizeof(tmp), "ХОД %d", d->turn);
        draw_text_shadow(d, 24, d->fh - 14 - CARD_H - 40, 2, tmp, 0xEEF2FFu);
        end_turn_rect(d, &ex, &ey, &ew, &eh);
        surrender_rect(d, &sx2, &sy2, &sw2, &sh2);
        draw_button(d, sx2, sy2, sw2, sh2,
                    d->phase == DUEL_PLAYER ? "Сдаться" : "", 0, 0);
        {
            int can_end = d->phase == DUEL_PLAYER && !animating(d);
            draw_button(d, ex, ey, ew, eh, "Конец хода", 1, !can_end);
            if (!can_end) fill_rect_alpha(d, ex, ey, ew, eh, 0x0B0F1Au, 0.45f);
        }
        draw_text_shadow(d, 180, d->fh - 14 - CARD_H - 32, 1,
                         "Нажмите на карту, чтобы сыграть · 1-8 и E — клавиатура", 0x9AA7C7u);
    }

    /* hand cards */
    for (i = 0; i < d->player.hand_n; i++) {
        int cx, cy, cw, ch;
        const DuelCardDef *def = &g_defs[d->player.hand[i]];
        int playable = d->phase == DUEL_PLAYER && !animating(d) &&
                       def->cost <= d->player.mana;
        int dimmed = def->cost > d->player.mana || d->phase == DUEL_ENEMY;
        duel_card_rect(d, i, &cx, &cy, &cw, &ch);
        if (i == d->hover_card && d->phase == DUEL_PLAYER) cy -= 14;
        if (d->deny_idx == i && d->deny_t > 0.0f)
            cx += (int)(sinf(d->time * 40.0f) * 3.0f * d->deny_t / 0.3f);
        draw_card_face(d, def, cx, cy, cw, ch, playable, dimmed, i);
    }

    /* particles + floaters */
    for (i = 0; i < DUEL_PARTS; i++) {
        DuelParticle *p = &d->parts[i];
        float a;
        if (p->life <= 0.0f) continue;
        a = p->life / p->max_life;
        fill_circle(d, p->x, p->y, p->size * (0.5f + 0.5f * a),
                    mix_col(p->col, 0x0B0F1Au, 1.0f - a));
    }
    for (i = 0; i < DUEL_FLOATS; i++) {
        DuelFloater *f = &d->floats[i];
        float t01;
        uint32_t col;
        if (f->dur <= 0.0f || f->t >= f->dur) continue;
        t01 = f->t / f->dur;
        col = mix_col(f->col, 0x0B0F1Au, t01 * t01);
        draw_text_shadow(d, (int)(f->x - (float)text_width(f->text, 2) * 0.5f),
                         (int)(f->y - t01 * 46.0f), 2, f->text, col);
    }

    /* flying card (on top of everything) */
    if (d->fly_active && d->pending_def >= 0) {
        float t = clampf_(d->fly_t, 0.0f, 1.0f);
        float ease = 1.0f - (1.0f - t) * (1.0f - t);
        int fx = (int)(d->fly_x0 + (d->fly_x1 - d->fly_x0) * ease);
        int fy = (int)(d->fly_y0 + (d->fly_y1 - d->fly_y0) * ease) -
                 (int)(sinf(ease * 3.14159f) * 26.0f);
        int lift = d->hover_card >= 0 ? 0 : 0;
        (void)lift;
        draw_card_face(d, &g_defs[d->pending_def], fx, fy, CARD_W, CARD_H, 0, 0, -1);
    }

    /* banner */
    if (d->banner_t > 0.0f && d->banner[0]) {
        float a = d->banner_t > 0.3f ? 1.0f : d->banner_t / 0.3f;
        uint32_t col = mix_col(0xEEF2FFu, 0x5A6A8Du, 1.0f - a);
        int tw = text_width(d->banner, 5);
        draw_text_shadow(d, (d->fw - tw) / 2, d->fh / 2 - 120, 5, d->banner, col);
    }

    /* menu overlay */
    if (d->phase == DUEL_MENU) {
        int px, py, pw, ph, i2;
        menu_panel_rect(&px, &py, &pw, &ph);
        fill_rect_alpha(d, 0, 0, d->fw, d->fh, 0x05080Fu, 0.86f);
        fill_rect(d, px, py, pw, ph, 0x18223Au);
        rect_outline(d, px, py, pw, ph, 0x2A3550u, 2);
        draw_text_shadow(d, px + pw / 2 - text_width("КАРТОЧНАЯ ДУЭЛЬ", 3) / 2,
                         py + 26, 3, "КАРТОЧНАЯ ДУЭЛЬ", 0xEEF2FFu);
        wrap_text(d, "Оригинальная карточная дуэль против ИИ: никаких кубиков — только колода, мана и карты. Сыграйте все карты, на которые хватает маны, затем жмите «Конец хода».",
                  px + 28, py + 86, pw - 56, 1, 18, 0x9AA7C7u);
        draw_text_shadow(d, px + 28, py + 150, 1, "СЛОЖНОСТЬ ПРОТИВНИКА:", 0xEEF2FFu);
        for (i2 = 0; i2 < 3; i2++) {
            int bx, by, bw, bh, sel;
            const char *label = i2 == 0 ? "Легко" : (i2 == 1 ? "Нормально" : "Сложно");
            menu_diff_rect(i2, &bx, &by, &bw, &bh);
            sel = d->difficulty == i2;
            fill_rect(d, bx, by, bw, bh, 0x0D1322u);
            rect_outline(d, bx, by, bw, bh, sel ? 0xFFD166u : 0x2A3550u, sel ? 3 : 2);
            draw_text_shadow(d, bx + (bw - text_width(label, 2)) / 2,
                             by + (bh - 20) / 2, 2, label, 0xEEF2FFu);
        }
        {
            int bx, by, bw, bh;
            duel_start_rect(d, &bx, &by, &bw, &bh);
            draw_button(d, bx, by, bw, bh, "Начать дуэль", 1, 0);
        }
        wrap_text(d, "© 2026 Дима Густенёв (Dimasi4ek229). Все права защищены. Код, названия карт, оформление и звуки — оригинальные, сторонних картинок и музыки нет.",
                  px + 28, py + 384, pw - 56, 1, 16, 0x9AA7C7u);
    }

    /* game over overlay */
    if (d->phase == DUEL_OVER && d->over_t <= 0.0f) {
        int px = 360, py = 120, pw = 560, ph = 460;
        int bx, by, bw, bh;
        char tmp[32];
        fill_rect_alpha(d, 0, 0, d->fw, d->fh, 0x05080Fu, 0.86f);
        fill_rect(d, px, py, pw, ph, 0x18223Au);
        rect_outline(d, px, py, pw, ph, 0x2A3550u, 2);
        draw_text_shadow(d, px + pw / 2 - text_width(d->winner == 0 ? "ПОБЕДА!" : "ПОРАЖЕНИЕ", 3) / 2,
                         py + 30, 3, d->winner == 0 ? "ПОБЕДА!" : "ПОРАЖЕНИЕ",
                         d->winner == 0 ? 0xFFD166u : 0xFF8A7Au);
        wrap_text(d, d->winner == 0
                  ? "Дракон Пустоты повержен! Отличная стратегия — без единого кубика."
                  : "Дракон оказался сильнее в этот раз. Попробуйте другую тактику!",
                  px + 28, py + 96, pw - 56, 1, 18, 0x9AA7C7u);
        /* stats */
        {
            int labels_ok = 1;
            (void)labels_ok;
            snprintf(tmp, sizeof(tmp), "%d", d->turn);
            fill_rect(d, px + 28, py + 180, 150, 64, 0x0D1322u);
            rect_outline(d, px + 28, py + 180, 150, 64, 0x2A3550u, 1);
            draw_text_shadow(d, px + 28 + 75 - text_width(tmp, 2) / 2, py + 192, 2, tmp, 0xEEF2FFu);
            draw_text_shadow(d, px + 28 + 75 - text_width("ходов", 1) / 2, py + 220, 1, "ходов", 0x9AA7C7u);
            snprintf(tmp, sizeof(tmp), "%d", d->stats_played);
            fill_rect(d, px + 205, py + 180, 150, 64, 0x0D1322u);
            rect_outline(d, px + 205, py + 180, 150, 64, 0x2A3550u, 1);
            draw_text_shadow(d, px + 205 + 75 - text_width(tmp, 2) / 2, py + 192, 2, tmp, 0xEEF2FFu);
            draw_text_shadow(d, px + 205 + 75 - text_width("карт сыграно", 1) / 2, py + 220, 1, "карт сыграно", 0x9AA7C7u);
            snprintf(tmp, sizeof(tmp), "%d", d->stats_dealt);
            fill_rect(d, px + 382, py + 180, 150, 64, 0x0D1322u);
            rect_outline(d, px + 382, py + 180, 150, 64, 0x2A3550u, 1);
            draw_text_shadow(d, px + 382 + 75 - text_width(tmp, 2) / 2, py + 192, 2, tmp, 0xEEF2FFu);
            draw_text_shadow(d, px + 382 + 75 - text_width("урона нанесено", 1) / 2, py + 220, 1, "урона нанесено", 0x9AA7C7u);
        }
        over_again_rect(&bx, &by, &bw, &bh);
        draw_button(d, 396, by, 220, bh, "Играть снова", 1, 0);
        draw_button(d, px + pw - 28 - 220, by, 220, bh, "В меню", 0, 0);
        draw_text_shadow(d, px + pw / 2 - text_width("© 2026 Дима Густенёв", 1) / 2,
                         py + 280, 1, "© 2026 Дима Густенёв (Dimasi4ek229)", 0x9AA7C7u);
        (void)bx; (void)bw;
    }
}
