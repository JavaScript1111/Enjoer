/*
 * Cube Arena - an original 3D arena duel demo written in pure C99.
 * Copyright (C) 2026 Dmitry Gustenev (Dimasi4ek229). All rights reserved.
 *
 * This is a clean-room work written from scratch for this project:
 * the code, the world layout, the colour palette, the bot behaviour
 * and every rendering routine below are original. The text is drawn
 * with the ComicRelief outline font (OFL 1.1, baked to contours in
 * font_outlines.h); the picture is drawn by a software rasterizer
 * into a framebuffer provided by the platform layer (headless),
 * or collected as camera-space faces for the
 * Vulkan backend in vk_render.c (same shaders as the main project).
 *
 * The core keeps no libc dependency (own math helpers, no malloc),
 * so the same arena.c builds unchanged for the headless runner and Vulkan.
 */
#ifndef CUBE_ARENA_H
#define CUBE_ARENA_H

#include <stddef.h>
#include <stdint.h>

/* Input bit mask passed to arena_frame() every tick. */
#define AK_W        (1u << 0)
#define AK_S        (1u << 1)
#define AK_A        (1u << 2)
#define AK_D        (1u << 3)
#define AK_UP       (1u << 4)
#define AK_DOWN     (1u << 5)
#define AK_LEFT     (1u << 6)
#define AK_RIGHT    (1u << 7)
#define AK_SPACE    (1u << 8)
#define AK_SHIFT    (1u << 9)
#define AK_P        (1u << 10)
#define AK_R        (1u << 11)
#define AK_H        (1u << 12)
#define AK_ESC      (1u << 13)
#define AK_MOUSEATK (1u << 14)
#define AK_ENTER    (1u << 15)

/* Sound events: take with arena_sfx_take(), platform maps them to beeps. */
enum {
    ASFX_NONE = 0,
    ASFX_SWING = 1,
    ASFX_HIT = 2,
    ASFX_HURT = 3,
    ASFX_PICKUP = 4,
    ASFX_WAVE_CLEAR = 5,
    ASFX_WAVE_START = 6,
    ASFX_DEATH = 7,
    ASFX_KILL = 8
};

/* Game states. */
enum {
    AST_PLAY = 0,
    AST_PAUSE = 1,
    AST_HELP = 2,
    AST_DEAD = 3
};

#define ARENA_MAX_BOTS     16
#define ARENA_MAX_PARTS    256
#define ARENA_MAX_PICKUPS  8
#define ARENA_MAX_BOXES    48
#define ARENA_MAX_CLOUDS   6

typedef struct {
    float x, z;        /* centre */
    float w, d, h, y0; /* size and base height */
    uint32_t col;      /* 0xRRGGBB */
    int solid;         /* collides with actors when non-zero */
} ABox;

typedef struct {
    int active;
    float x, z, yaw;
    float hp, maxhp, speed;
    float atk_cd, flash, lunge;
    float kvx, kvz;    /* knockback velocity */
    float phase;       /* personal animation phase */
    int colidx;
} ABot;

typedef struct {
    float x, y, z;
    float vx, vy, vz;
    float life, maxlife;
    uint32_t col;
    float size;
} AParticle;

typedef struct {
    int active;
    int type;          /* 0 = medkit, 1 = speed boots */
    float x, z, phase;
} APickup;

typedef struct {
    float x, z;        /* centre, drifts slowly */
} ACloud;

typedef struct {
    uint32_t *fb;      /* caller-owned framebuffer, 0xAARRGGBB pixels */
    int fw, fh;

    float time;
    uint32_t rng;
    int state;
    uint32_t prev_keys;

    /* Player. */
    float px, pz, yaw, pitch;
    float hp, maxhp;
    float eye_y;
    float atk_cd, punch_t;
    float bob_phase, bob_amt;
    float hurt_t, hitmarker_t, last_hurt_ago;
    float boost_t;

    /* Run progress. */
    int score, wave, kills;
    int spawn_queue;
    float spawn_t;
    int intermission_on;
    float intermission_t;

    /* On-screen messages. */
    int banner;        /* 1 = wave, 2 = wave clear, 3 = died */
    float banner_t;
    int message;       /* 1 = +30 HP, 2 = speed up */
    float message_t;

    int sfx;

    ABox boxes[ARENA_MAX_BOXES];
    int box_count;
    ABot bots[ARENA_MAX_BOTS];
    AParticle parts[ARENA_MAX_PARTS];
    int part_cursor;
    APickup pickups[ARENA_MAX_PICKUPS];
    ACloud clouds[ARENA_MAX_CLOUDS];
} Arena;

/* fb must point to fw*fh uint32_t pixels owned by the caller. */
void arena_init(Arena *a, uint32_t *fb, int fw, int fh);
void arena_reset_run(Arena *a);

/* Advance the simulation by dt seconds (clamped internally),
 * then call arena_render() to redraw the framebuffer. */
void arena_frame(Arena *a, float dt, uint32_t keys, float mouse_dx, float mouse_dy);
void arena_render(Arena *a);

/* Returns the pending sound event (ASFX_*) and clears it. */
int arena_sfx_take(Arena *a);

/* ------------------------------------------------------------------ */
/* GPU path: the same scene collection the software renderer uses,    */
/* exposed as painter-sorted camera-space faces for hardware          */
/* rasterizers (see platform_vulkan_*.c). Vertices are camera-space   */
/* (x right, y up, z forward); project with arena_gpu_project().      */
/* ------------------------------------------------------------------ */

typedef struct { float x, y, z; } ASceneVec;

#define ARENA_SCENE_MAXV 6

typedef struct {
    ASceneVec v[ARENA_SCENE_MAXV];
    int n;
    uint32_t col;   /* 0xRRGGBB, already shaded and fogged */
    float depth;    /* average camera-space z */
} ASceneFace;

/* Fills the face list (sky/sun are provided separately, see below).
 * Must be called after arena_frame(), before reading the faces. */
void arena_gpu_prepare(Arena *a);
const ASceneFace *arena_gpu_faces(Arena *a, int *count_out);
float arena_gpu_focal(Arena *a);
void arena_gpu_project(Arena *a, float cx, float cy, float cz, float *sx, float *sy);
/* Returns non-zero when the point is in front of the near plane. */
int arena_gpu_world_to_screen(Arena *a, float wx, float wy, float wz,
                              float *sx, float *sy, float *depth);
void arena_gpu_sky(Arena *a, float *horizon_y, uint32_t *top, uint32_t *horizon);
int arena_gpu_sun(Arena *a, float *sx, float *sy, float *radius_px);

/* Draws glove + HUD + overlays into a fully transparent framebuffer
 * (straight alpha), for compositing over the GPU-rendered scene. */
void arena_render_overlay(Arena *a, uint32_t *fb);

#endif /* CUBE_ARENA_H */
