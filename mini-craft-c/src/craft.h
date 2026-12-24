/*
 * Mini Craft - a tiny first-person voxel sandbox in pure C99.
 * Copyright (C) 2026 Dmitry Gustenev (Dimasi4ek229). All rights reserved.
 *
 * Original code written from scratch for this project: block world
 * generation, first-person physics with AABB collision, voxel
 * raycasting (break / place), a painter-sorted software renderer for
 * the headless runner and a camera-space face list for the Vulkan
 * backend (vk_render.c, same shader interface as the main project).
 *
 * Text is drawn with the ComicRelief outline font (OFL 1.1, baked to
 * contours in font_outlines.h). No third-party code or assets.
 */
#ifndef MINI_CRAFT_H
#define MINI_CRAFT_H

#include <stddef.h>
#include <stdint.h>

/* Input bit mask passed to craft_frame() every tick. */
#define CK_W        (1u << 0)
#define CK_A        (1u << 1)
#define CK_S        (1u << 2)
#define CK_D        (1u << 3)
#define CK_SPACE    (1u << 4)   /* jump */
#define CK_SHIFT    (1u << 5)   /* run  */
#define CK_BREAK    (1u << 6)   /* left mouse: break block */
#define CK_PLACE    (1u << 7)   /* right mouse: place block */
#define CK_1        (1u << 8)
#define CK_2        (1u << 9)
#define CK_3        (1u << 10)
#define CK_4        (1u << 11)
#define CK_5        (1u << 12)
#define CK_6        (1u << 13)

/* Block ids. */
enum {
    CB_AIR = 0,
    CB_GRASS,
    CB_DIRT,
    CB_STONE,
    CB_WOOD,     /* log */
    CB_PLANKS,
    CB_LEAVES,
    CB_SAND,
    CB_COUNT
};

#define CB_WORLD_X 64
#define CB_WORLD_Y 32
#define CB_WORLD_Z 64

/* Actions the platform may turn into beeps (craft_take_action). */
enum {
    CBACT_NONE = 0,
    CBACT_BREAK = 1,
    CBACT_PLACE = 2
};

typedef struct {
    /* Caller-owned framebuffer, 0xAARRGGBB pixels. */
    uint32_t *fb;
    int fw, fh;

    uint8_t blocks[CB_WORLD_X * CB_WORLD_Y * CB_WORLD_Z];

    /* Player: feet position (centre of the AABB footprint). */
    float px, py, pz;
    float vx, vy, vz;
    float yaw, pitch;
    int on_ground;
    uint32_t prev_keys;

    int selected;          /* hotbar slot 0..5 -> block id below */
    float action_cd;
    int action;            /* CBACT_* pending for the platform */
    int broken, placed;    /* lifetime counters (stats / tests) */

    /* Raycast target from the last frame step. */
    int has_target;
    int tx, ty, tz;        /* hit block cell */
    int nx, ny, nz;        /* face normal of the hit */

    float time;
    uint32_t rng;
} Craft;

void craft_init(Craft *c, uint32_t *fb, int fw, int fh);
void craft_frame(Craft *c, float dt, uint32_t keys, float mouse_dx, float mouse_dy);

/* Software render into c->fb (headless runner). */
void craft_render(Craft *c);

/* Returns pending CBACT_* and clears it. */
int craft_take_action(Craft *c);

/* Block introspection (tests / platform). */
int craft_block(const Craft *c, int x, int y, int z);
const char *craft_block_name(int block_id);

/* ------------------------------------------------------------------ */
/* GPU path: painter-sorted camera-space faces, like the Cube Arena   */
/* core. Vertices are camera-space (x right, y up, z forward);        */
/* project with craft_gpu_project().                                  */
/* ------------------------------------------------------------------ */

typedef struct { float x, y, z; } CSceneVec;

typedef struct {
    CSceneVec v[6];  /* near-plane clipped polygon, up to 6 verts */
    int n;
    uint32_t col;    /* 0xRRGGBB, shaded and fogged */
    float depth;     /* average camera-space z */
} CSceneFace;

/* Fills the face list. Call after craft_frame(), before reading it. */
void craft_gpu_prepare(Craft *c);
const CSceneFace *craft_gpu_faces(Craft *c, int *count_out);
float craft_gpu_focal(Craft *c);
void craft_gpu_project(Craft *c, float cx, float cy, float cz, float *sx, float *sy);
void craft_gpu_sky(Craft *c, float *horizon_y, uint32_t *top, uint32_t *horizon);
/* Target block highlight: returns 1 and fills cell + normal when set. */
int craft_gpu_target(Craft *c, int *x, int *y, int *z);

/* Draws crosshair + hotbar + help text into a fully transparent
 * framebuffer (straight alpha) for compositing over the GPU scene. */
void craft_render_overlay(Craft *c, uint32_t *fb);

#endif /* MINI_CRAFT_H */
