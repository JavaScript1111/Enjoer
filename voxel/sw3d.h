/*
 * sw3d.h - tiny software Z-buffer 3D renderer for Cubic Battle 4: Voxel.
 *
 * PC renders through this directly (like the PC version of CB4 uses a software
 * rasterizer); the Android build pushes the same framebuffer through Vulkan as
 * a fullscreen texture (CB4 on Android also goes through Vulkan).
 *
 * Textures: two 256x256 RGBA8 atlases.
 *   atlas 0 - procedural voxel block tiles (16x16 grid of 16px tiles, 256 tiles)
 *   atlas 1 - CB4 character portraits (8 slots of 64x64)
 *
 * All coordinates are world-space meters. Blocks are 1m voxels.
 */
#ifndef CB4_SW3D_H
#define CB4_SW3D_H

#include <stdint.h>

#define SW3D_BLOCK_TILES   6     /* keep the block atlas tiny and hot */
#define SW3D_MAX_FACES_TEX 8     /* portrait slots in atlas 1 */

#define ATLAS 256          /* block atlas, px */
#define BLOCK_TILE 16      /* px per block tile */
#define FACES_ATLAS 256    /* faces atlas, px */
#define FACE_TILE 64       /* px per portrait slot */

extern uint32_t atlasBlocks[ATLAS * ATLAS];
extern uint32_t atlasFaces[FACES_ATLAS * FACES_ATLAS];

typedef struct {
    float x, y, z;
} v3;

typedef struct {
    float m[16];
} Mat4;

typedef struct {
    int w, h;
    uint32_t *color;    /* RGBA8, w*h */
    float *depth;       /* w*h, 1.0 = far */
} Sw3d;

/* Init/shutdown ---------------------------------------------------------- */
int  sw3d_init(Sw3d *s, int w, int h);
void sw3d_shutdown(Sw3d *s);

/* Frame ------------------------------------------------------------------ */
void sw3d_begin_frame(Sw3d *s, float skyTop, float skyHorizon, float horizonY, float timeSec);
void sw3d_end_frame(Sw3d *s);

/* Camera: position + yaw/pitch in degrees, fov in degrees ---------------- */
void sw3d_set_camera(Sw3d *s, v3 pos, float yawDeg, float pitchDeg, float fovDeg);

/* Drawing ---------------------------------------------------------------- */
/* Draw a textured (or untextured via tex=-1) quad from 4 world-space verts,
 * uv in 0..1 of an atlas tile. shade = extra brightness multiplier. */
void sw3d_quad(Sw3d *s, int atlas, float x0, float y0, float x1, float y1,
               float x2, float y2, float x3, float y3,
               float v00x, float v00y, float v10x, float v10y, float v11x, float v11y, float v01x, float v01y,
               uint32_t tint, float shade, float fogDist);

/* Convenience: draw one axis-aligned voxel face. */
void sw3d_voxel_face(Sw3d *s, int atlas, int tile,
                     float x0, float y0, float z0, float x1, float y1, float z1,
                     int face, uint32_t tint, float shade, float fog);

/* Untextured filled triangle with flat shade (particles). */
void sw3d_tri_flat(Sw3d *s, v3 a, v3 b, v3 c, uint32_t argb, float fog);

/* HUD -------------------------------------------------------------------- */
void sw3d_rect(Sw3d *s, float x, float y, float w, float h, uint32_t argb);
void sw3d_rect_border(Sw3d *s, float x, float y, float w, float h, uint32_t argb, float t);
void sw3d_text(Sw3d *s, float x, float y, float scale, uint32_t argb, const char *utf8);
float sw3d_text_width(float scale, const char *utf8);

/* Textures --------------------------------------------------------------- */
int  sw3d_load_portrait(Sw3d *s, int slot, const char *pngPath);  /* returns 1 on success */
void sw3d_gen_block_atlas(Sw3d *s);                                /* procedural tiles */

/* Block tiles ------------------------------------------------------------ */
enum {
    TILE_GRASS_TOP = 0,
    TILE_GRASS_SIDE = 1,
    TILE_DIRT = 2,
    TILE_STONE = 3,
    TILE_LOG_SIDE = 4,
    TILE_LOG_TOP = 5,
    TILE_LEAVES = 6,
    TILE_SAND = 7,
    TILE_LAVA = 8,
    TILE_PLANKS = 9,
    TILE_OBSIDIAN = 10,
    TILE_SNOW = 11,
    TILE_COUNT = 16
};

#endif

/* Project a world point to screen pixels; returns 1 if in front of camera. */
int sw3d_project(Sw3d *s, v3 p, float *sx, float *sy);

/* Rotated (yaw) quad; atlas: 0 blocks, 1 faces, -1 flat tint. Local-space
 * corners; origin is the entity anchor in world space. */
void sw3d_quad_rot(Sw3d *s, int atlas, int tile, v3 origin, float yawDeg,
                   v3 a, v3 b, v3 c, v3 d, uint32_t tint, float shade);

/* Screen-space textured rect (HUD/menu). */
void sw3d_tex_rect(Sw3d *s, int atlas, int tile, float x, float y, float w, float h, uint32_t tint);
