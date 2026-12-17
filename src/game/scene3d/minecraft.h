#ifndef ENJOER_MINECRAFT_H
#define ENJOER_MINECRAFT_H

#include <stddef.h>
#include <stdint.h>
#include "game/scene3d/corridor.h"

/* Block types. */
enum {
    MC_BLOCK_AIR = 0,
    MC_BLOCK_GRASS,
    MC_BLOCK_DIRT,
    MC_BLOCK_STONE,
    MC_BLOCK_WOOD,
    MC_BLOCK_LEAVES,
    MC_BLOCK_SAND,
    MC_BLOCK_WATER,
    MC_BLOCK_COUNT
};

/* Block alpha values (for alpha testing, like Somber shader alphaTestRef = 0.1). */
#define MC_ALPHA_WATER 0.6f
#define MC_ALPHA_LEAVES 0.5f
#define MC_ALPHA_OPAQUE 1.0f

/* Chunk dimensions. */
#define MC_CHUNK_W 16
#define MC_CHUNK_H 16
#define MC_CHUNK_D 16

/* Player state exposed to the renderer. */
typedef struct {
    float x, y, z;        /* World position (feet/eye level). */
    float yaw, pitch;     /* Camera angles in radians. */
    float vx, vy, vz;     /* Velocity. */
    int on_ground;
    int selected_block;   /* Currently selected block type to place. */
    int break_block;      /* Set to 1 to break block under crosshair. */
    int place_block;      /* Set to 1 to place selected block under crosshair. */
} MCPlayer;

/* World state. */
typedef struct {
    MCPlayer player;
    int world_seed;
    int render_distance;  /* Chunks to render around player. */
} MCWorld;

/* Global world instance (defined in minecraft.c). */
extern MCWorld g_world;

/* Block lookup (ported from Somber gbuffers shaders). */
uint8_t mc_block_at(int wx, int wy, int wz);
uint32_t mc_block_color(int block);
float mc_block_alpha(int block);

/* Initialize the world and player. */
void mc_world_init(MCWorld *w, int seed);

/* Update player physics and input (call once per frame). */
void mc_world_update(MCWorld *w, double dt);

/* Build the visible chunk mesh into `out`. Returns vertex count. */
size_t mc_build_mesh(const MCWorld *w, EnVertex3D *out, size_t capacity);

/* Set touch look delta (radians). Call from input handling. */
void mc_look(MCWorld *w, float dx, float dy);

/* Set movement intent (-1..1). Call from input handling. */
void mc_move(MCWorld *w, float forward, float right);

/* Jump request. */
void mc_jump(MCWorld *w);

/* Touch break / place under crosshair. */
void mc_break(MCWorld *w);
void mc_place(MCWorld *w, int block_type);

/* Draw the voxel world and HUD with the stable 2D Vulkan command path. */
void mc_draw_world(const MCWorld *w);
void mc_draw_hud(const MCWorld *w);

/* Lifecycle wrapper: push DS_CMD_MINECRAFT command. Called from game loop. */
void ds_gfx_minecraft(float x, float y, float z, float yaw, float pitch);

#endif
