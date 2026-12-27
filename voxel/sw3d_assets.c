/* sw3d_assets.c - procedural block atlas + CB4 portrait atlases. */
#include "sw3d.h"
#include <math.h>
#include <string.h>
#include <stdlib.h>

#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"

/* xorshift32 PRNG */
static uint32_t gSeed = 0x12345678u;
static uint32_t xs32(void) {
    uint32_t x = gSeed;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    gSeed = x; return x;
}
static float hash2(int x, int y, uint32_t seed) {
    uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u + seed * 2246822519u;
    h = (h ^ (h >> 13)) * 1274126177u;
    h = h ^ (h >> 16);
    return (float)(h & 0xFFFFFF) / (float)0xFFFFFF;
}
static float valueNoise(float x, float y, uint32_t seed) {
    int xi = (int)floorf(x), yi = (int)floorf(y);
    float xf = x - xi, yf = y - yi;
    float u = xf * xf * (3 - 2 * xf), v = yf * yf * (3 - 2 * yf);
    float a = hash2(xi, yi, seed), b = hash2(xi + 1, yi, seed);
    float c = hash2(xi, yi + 1, seed), d = hash2(xi + 1, yi + 1, seed);
    return a + (b - a) * u + (c - a) * v + (a - b - c + d) * u * v;
}
static float fbm(float x, float y, uint32_t seed) {
    return valueNoise(x, y, seed) * 0.6f + valueNoise(x * 2.3f, y * 2.3f, seed + 99) * 0.3f + valueNoise(x * 5.1f, y * 5.1f, seed + 7) * 0.1f;
}

static void putTile(int tile, int px, int py, uint32_t argb) {
    int tc = tile % 16, tr = tile / 16;
    atlasBlocks[(tr * 16 + py) * ATLAS + tc * 16 + px] = argb;
}

void sw3d_gen_block_atlas(Sw3d *s) {
    (void)s;
    for (int ty = 0; ty < 16; ty++)
        for (int tx = 0; tx < 16; tx++)
            for (int py = 0; py < 16; py++)
                for (int px = 0; px < 16; px++)
                    putTile(0, px, py, 0xFF5DA75Au); /* filler = grass */

    for (int y = 0; y < 16; y++) for (int x = 0; x < 16; x++) {
        float n = fbm(x * 0.35f, y * 0.35f, 11);
        /* TILE_GRASS_TOP */
        uint8_t g = (uint8_t)(105 + n * 70), r = (uint8_t)(70 + n * 45), b = (uint8_t)(45 + n * 25);
        if (hash2(x, y, 4242) > 0.93f) { r = (uint8_t)(r + 30); g = (uint8_t)(g + 20); } /* sun flecks */
        putTile(TILE_GRASS_TOP, x, y, 0xFF000000u | ((uint32_t)r << 16) | ((uint32_t)g << 8) | b);
        /* TILE_DIRT */
        float n2 = fbm(x * 0.4f, y * 0.4f, 777);
        r = (uint8_t)(95 + n2 * 60); g = (uint8_t)(65 + n2 * 40); b = (uint8_t)(40 + n2 * 25);
        putTile(TILE_DIRT, x, y, 0xFF000000u | ((uint32_t)r << 16) | ((uint32_t)g << 8) | b);
        /* TILE_GRASS_SIDE: dirt below, grass top edge */
        if (y < 4) {
            float n3 = fbm(x * 0.35f, y * 0.35f, 11);
            r = (uint8_t)(70 + n3 * 45); g = (uint8_t)(105 + n3 * 70); b = (uint8_t)(45 + n3 * 25);
            if (y == 3 && hash2(x, 0, 31337) > 0.5f) g = (uint8_t)(g + 30);
            putTile(TILE_GRASS_SIDE, x, y, 0xFF000000u | ((uint32_t)r << 16) | ((uint32_t)g << 8) | b);
        } else {
            putTile(TILE_GRASS_SIDE, x, y, atlasBlocks[(0 * 16 + y) * ATLAS + 2 * 16 + x]);
        }
        /* TILE_STONE */
        float n4 = fbm(x * 0.5f, y * 0.5f, 555);
        r = (uint8_t)(110 + n4 * 55); g = (uint8_t)(110 + n4 * 55); b = (uint8_t)(112 + n4 * 55);
        if (hash2(x / 4, y / 4, 888) > 0.82f) { r = (uint8_t)(r * 0.72f); g = (uint8_t)(g * 0.72f); b = (uint8_t)(b * 0.72f); }
        putTile(TILE_STONE, x, y, 0xFF000000u | ((uint32_t)r << 16) | ((uint32_t)g << 8) | b);
        /* TILE_LOG_SIDE: vertical bark stripes */
        float stripe = 0.55f + 0.45f * fabsf(sinf(x * 1.4f + fbm(x * 0.5f, y * 0.15f, 51) * 2.0f));
        r = (uint8_t)(96 * stripe + 30); g = (uint8_t)(66 * stripe + 20); b = (uint8_t)(36 * stripe + 10);
        putTile(TILE_LOG_SIDE, x, y, 0xFF000000u | ((uint32_t)r << 16) | ((uint32_t)g << 8) | b);
        /* TILE_LOG_TOP: rings */
        float cx = x - 7.5f, cy = y - 7.5f;
        float ring = 0.5f + 0.5f * sinf(sqrtf(cx * cx + cy * cy) * 2.4f);
        r = (uint8_t)(150 + ring * 50); g = (uint8_t)(120 + ring * 40); b = (uint8_t)(70 + ring * 25);
        putTile(TILE_LOG_TOP, x, y, 0xFF000000u | ((uint32_t)r << 16) | ((uint32_t)g << 8) | b);
        /* TILE_LEAVES */
        float n5 = fbm(x * 0.6f, y * 0.6f, 314);
        r = (uint8_t)(28 + n5 * 40); g = (uint8_t)(72 + n5 * 60); b = (uint8_t)(18 + n5 * 30);
        if (hash2(x, y, 6060) > 0.88f) { r = (uint8_t)(r + 25); g = (uint8_t)(g + 35); }
        putTile(TILE_LEAVES, x, y, 0xFF000000u | ((uint32_t)r << 16) | ((uint32_t)g << 8) | b);
        /* TILE_SAND */
        float n6 = fbm(x * 0.45f, y * 0.45f, 2718);
        r = (uint8_t)(205 + n6 * 35); g = (uint8_t)(190 + n6 * 32); b = (uint8_t)(140 + n6 * 30);
        putTile(TILE_SAND, x, y, 0xFF000000u | ((uint32_t)r << 16) | ((uint32_t)g << 8) | b);
        /* TILE_LAVA */
        float n7 = fbm(x * 0.38f, y * 0.38f, 1618);
        if (n7 > 0.62f) { r = 255; g = (uint8_t)(120 + n7 * 100); b = 20; }
        else if (n7 > 0.45f) { r = (uint8_t)(200 + n7 * 55); g = (uint8_t)(60 + n7 * 60); b = 8; }
        else { r = (uint8_t)(90 + n7 * 90); g = 6; b = 4; }
        putTile(TILE_LAVA, x, y, 0xFF000000u | ((uint32_t)r << 16) | ((uint32_t)g << 8) | b);
        /* TILE_PLANKS */
        float seam = (y % 4 == 3) ? 0.55f : 1.0f;
        float n8 = fbm(x * 0.3f, y * 0.3f, 999) * 0.25f + 0.8f;
        r = (uint8_t)((150 * n8) * seam); g = (uint8_t)((112 * n8) * seam); b = (uint8_t)((62 * n8) * seam);
        putTile(TILE_PLANKS, x, y, 0xFF000000u | ((uint32_t)r << 16) | ((uint32_t)g << 8) | b);
        /* TILE_OBSIDIAN */
        float n9 = fbm(x * 0.5f, y * 0.5f, 123);
        r = (uint8_t)(14 + n9 * 22); g = (uint8_t)(10 + n9 * 16); b = (uint8_t)(30 + n9 * 40);
        if (hash2(x, y, 909) > 0.90f) { b = (uint8_t)(b + 60); r = (uint8_t)(r + 30); }
        putTile(TILE_OBSIDIAN, x, y, 0xFF000000u | ((uint32_t)r << 16) | ((uint32_t)g << 8) | b);
        /* TILE_SNOW */
        float n10 = fbm(x * 0.4f, y * 0.4f, 32);
        r = (uint8_t)(235 + n10 * 18); g = (uint8_t)(240 + n10 * 14); b = (uint8_t)(248 + n10 * 7);
        putTile(TILE_SNOW, x, y, 0xFF000000u | ((uint32_t)r << 16) | ((uint32_t)g << 8) | b);
    }
}

static void blitToFaceAtlas(int slot, const uint32_t *src, int sw, int sh) {
    int ox = (slot % 4) * FACE_TILE, oy = (slot / 4) * FACE_TILE;
    for (int y = 0; y < FACE_TILE; y++) {
        for (int x = 0; x < FACE_TILE; x++) {
            float sx = (float)x / FACE_TILE * sw, sy = (float)y / FACE_TILE * sh;
            int x0 = (int)sx, y0 = (int)sy, x1 = x0 + 1 < sw ? x0 + 1 : x0, y1 = y0 + 1 < sh ? y0 + 1 : y0;
            float fx = sx - x0, fy = sy - y0;
            uint32_t p00 = src[(size_t)y0 * sw + x0], p10 = src[(size_t)y0 * sw + x1];
            uint32_t p01 = src[(size_t)y1 * sw + x0], p11 = src[(size_t)y1 * sw + x1];
            uint32_t outc[4];
            for (int ch = 0; ch < 4; ch++) {
                uint32_t sh_ = ch * 8;
                float a_ = ((p00 >> sh_) & 0xFF) * (1 - fx) * (1 - fy) + ((p10 >> sh_) & 0xFF) * fx * (1 - fy)
                         + ((p01 >> sh_) & 0xFF) * (1 - fx) * fy + ((p11 >> sh_) & 0xFF) * fx * fy;
                outc[ch] = (uint32_t)(a_ + 0.5f);
            }
            atlasFaces[(size_t)(oy + y) * FACES_ATLAS + ox + x] =
                (outc[3] << 24) | (outc[2] << 16) | (outc[1] << 8) | outc[0];
        }
    }
}

int sw3d_load_portrait(Sw3d *s, int slot, const char *pngPath) {
    (void)s;
    int w = 0, h = 0, n = 0;
    stbi_uc *img = stbi_load(pngPath, &w, &h, &n, 4);
    if (!img) return 0;
    /* stbi is RGBA8; atlas stores ARGB - swap R/B in place */
    size_t cnt = (size_t)w * (size_t)h;
    for (size_t i = 0; i < cnt; i++) { uint8_t t = img[i * 4]; img[i * 4] = img[i * 4 + 2]; img[i * 4 + 2] = t; }
    blitToFaceAtlas(slot, (const uint32_t *)img, w, h);
    stbi_image_free(img);
    return 1;
}
