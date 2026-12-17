/* Enjoer Minecraft-like voxel game module.
 * Renders a first-person block world using the existing 3D pipeline.
 * World logic, physics, and mesh generation live here.
 */

#include "minecraft.h"
#include "engine/runtime.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

/* ---------------------------------------------------------------- */
/* Simple 3D noise for terrain height.                              */
/* ---------------------------------------------------------------- */

static float mc_noise2(int x, int z, int seed) {
    unsigned n = (unsigned)(x * 73913 + z * 2813 + seed * 977);
    n = (n ^ (n << 13)) * 0x45d9f3bu;
    n = (n ^ (n >> 16)) * 0x45d9f3bu;
    n = (n ^ (n >> 16));
    return (float)(n & 0x7fffffu) / (float)0x800000u * 2.0f - 1.0f;
}

static float mc_terrain_height(int x, int z, int seed) {
    float n1 = mc_noise2(x, z, seed);
    float n2 = mc_noise2(x / 4, z / 4, seed + 1);
    float n3 = mc_noise2(x / 16, z / 16, seed + 2);
    float h = n1 * 3.0f + n2 * 6.0f + n3 * 10.0f + 4.0f;
    if (h < 1.0f) h = 1.0f;
    return h;
}

/* ---------------------------------------------------------------- */
/* Block world storage (sparse chunk map).                          */
/* ---------------------------------------------------------------- */

typedef struct {
    int cx, cz;
    uint8_t blocks[MC_CHUNK_W * MC_CHUNK_H * MC_CHUNK_D];
} MCChunk;

#define MC_MAX_CHUNKS 256

typedef struct {
    MCChunk chunks[MC_MAX_CHUNKS];
    int chunk_count;
} MCChunkMap;

static MCChunkMap g_chunks = {0};

static int mc_chunk_index(int cx, int cz) {
    for (int i = 0; i < g_chunks.chunk_count; ++i)
        if (g_chunks.chunks[i].cx == cx && g_chunks.chunks[i].cz == cz)
            return i;
    return -1;
}

static MCChunk *mc_chunk_get(int cx, int cz) {
    int idx = mc_chunk_index(cx, cz);
    return idx < 0 ? NULL : &g_chunks.chunks[idx];
}

static MCChunk *mc_chunk_create(int cx, int cz, int seed) {
    if (g_chunks.chunk_count >= MC_MAX_CHUNKS) return NULL;
    MCChunk *c = &g_chunks.chunks[g_chunks.chunk_count++];
    c->cx = cx; c->cz = cz;
    memset(c->blocks, 0, sizeof(c->blocks));
    int bx = cx * MC_CHUNK_W;
    int bz = cz * MC_CHUNK_D;
    for (int z = 0; z < MC_CHUNK_D; ++z) {
        for (int x = 0; x < MC_CHUNK_W; ++x) {
            int wx = bx + x;
            int wz = bz + z;
            int top = (int)mc_terrain_height(wx, wz, seed);
            for (int y = 0; y < MC_CHUNK_H; ++y) {
                uint8_t block = MC_BLOCK_AIR;
                if (y < top - 2) block = MC_BLOCK_STONE;
                else if (y < top) block = MC_BLOCK_DIRT;
                else if (y == top) block = MC_BLOCK_GRASS;
                int idx = (y * MC_CHUNK_D + z) * MC_CHUNK_W + x;
                c->blocks[idx] = block;
            }
        }
    }
    return c;
}

uint8_t mc_block_at(int wx, int wy, int wz) {
    if (wy < 0 || wy >= MC_CHUNK_H) return MC_BLOCK_AIR;
    int cx = wx >= 0 ? wx / MC_CHUNK_W : -((-wx + MC_CHUNK_W - 1) / MC_CHUNK_W);
    int cz = wz >= 0 ? wz / MC_CHUNK_D : -((-wz + MC_CHUNK_D - 1) / MC_CHUNK_D);
    int lx = wx - cx * MC_CHUNK_W;
    int lz = wz - cz * MC_CHUNK_D;
    MCChunk *c = mc_chunk_get(cx, cz);
    if (!c) c = mc_chunk_create(cx, cz, 42);
    if (!c) return MC_BLOCK_AIR;
    int idx = (wy * MC_CHUNK_D + lz) * MC_CHUNK_W + lx;
    return c->blocks[idx];
}

static void mc_set_block(int wx, int wy, int wz, uint8_t block) {
    if (wy < 0 || wy >= MC_CHUNK_H) return;
    int cx = wx >= 0 ? wx / MC_CHUNK_W : -((-wx + MC_CHUNK_W - 1) / MC_CHUNK_W);
    int cz = wz >= 0 ? wz / MC_CHUNK_D : -((-wz + MC_CHUNK_D - 1) / MC_CHUNK_D);
    int lx = wx - cx * MC_CHUNK_W;
    int lz = wz - cz * MC_CHUNK_D;
    MCChunk *c = mc_chunk_get(cx, cz);
    if (!c) c = mc_chunk_create(cx, cz, 42);
    if (!c) return;
    int idx = (wy * MC_CHUNK_D + lz) * MC_CHUNK_W + lx;
    c->blocks[idx] = block;
}

/* ---------------------------------------------------------------- */
/* Block colors.                                                    */
/* ---------------------------------------------------------------- */

uint32_t mc_block_color(int block) {
    /* Little-endian VK_FORMAT_R8G8B8A8 colours are stored as AABBGGRR. */
    switch (block) {
        case MC_BLOCK_GRASS:  return 0xff50af4cu;
        case MC_BLOCK_DIRT:   return 0xff485579u;
        case MC_BLOCK_STONE:  return 0xff9e9e9eu;
        case MC_BLOCK_WOOD:   return 0xff636e8du;
        case MC_BLOCK_LEAVES: return 0xff327d2eu;
        case MC_BLOCK_SAND:   return 0xff4fd5ffu;
        case MC_BLOCK_WATER:  return 0xfff6b629u;
        default:              return 0xffffffffu;
    }
}

float mc_block_alpha(int block) {
    switch (block) {
        case MC_BLOCK_WATER:  return MC_ALPHA_WATER;
        case MC_BLOCK_LEAVES: return MC_ALPHA_LEAVES;
        default:              return MC_ALPHA_OPAQUE;
    }
}

/* ---------------------------------------------------------------- */
/* Player state.                                                    */
/* ---------------------------------------------------------------- */

MCWorld g_world;

/* ---------------------------------------------------------------- */
/* Player physics.                                                  */
/* ---------------------------------------------------------------- */

static int mc_solid_at(float x, float y, float z) {
    return mc_block_at((int)floorf(x), (int)floorf(y), (int)floorf(z)) != MC_BLOCK_AIR;
}

static int mc_point_inside_solid(float px, float py, float pz) {
    float hx = 0.3f;
    for (int dy = 0; dy <= 1; ++dy) {
        float y = py + (float)dy * 1.8f;
        for (int dx = -1; dx <= 1; dx += 2) {
            for (int dz = -1; dz <= 1; dz += 2) {
                if (mc_solid_at(px + (float)dx * hx, y, pz + (float)dz * hx)) return 1;
            }
        }
    }
    return 0;
}

void mc_world_init(MCWorld *w, int seed) {
    g_chunks.chunk_count = 0;
    w->world_seed = seed;
    /* One chunk ring keeps the complete visible mesh below the 16-bit renderer limit. */
    w->render_distance = 1;
    w->player.x = 8.0f; w->player.z = 8.0f;
    w->player.y = 2.0f;
    for (int y = MC_CHUNK_H - 1; y >= 0; --y) {
        if (mc_block_at(8, y, 8) != MC_BLOCK_AIR) {
            w->player.y = (float)y + 1.01f;
            break;
        }
    }
    w->player.yaw = 0.0f; w->player.pitch = 0.0f;
    w->player.vx = 0; w->player.vy = 0; w->player.vz = 0;
    w->player.on_ground = 0;
    w->player.selected_block = MC_BLOCK_GRASS;
    w->player.break_block = 0;
    w->player.place_block = 0;
    g_world = *w;
}

void mc_look(MCWorld *w, float dx, float dy) {
    w->player.yaw += dx;
    w->player.pitch -= dy;
    if (w->player.pitch > 1.4f) w->player.pitch = 1.4f;
    if (w->player.pitch < -1.4f) w->player.pitch = -1.4f;
}

void mc_move(MCWorld *w, float forward, float right) {
    /* Movement follows the camera instead of fixed world axes. */
    float sy = sinf(w->player.yaw);
    float cy = cosf(w->player.yaw);
    w->player.vx += (forward * sy + right * cy) * 2.5f;
    w->player.vz += (-forward * cy + right * sy) * 2.5f;
}

void mc_jump(MCWorld *w) {
    if (w->player.on_ground) {
        w->player.vy = 7.0f;
        w->player.on_ground = 0;
    }
}

void mc_break(MCWorld *w) {
    float px = w->player.x, py = w->player.y + 1.6f, pz = w->player.z;
    float cx = cosf(w->player.yaw), sx = sinf(w->player.yaw);
    float cp = cosf(w->player.pitch), sp = sinf(w->player.pitch);
    float dx = sx * cp, dy = sp, dz = -cx * cp;
    float max_dist = 5.0f;
    for (float t = 0; t < max_dist; t += 0.12f) {
        int wx = (int)floorf(px + dx * t);
        int wy = (int)floorf(py + dy * t);
        int wz = (int)floorf(pz + dz * t);
        if (mc_block_at(wx, wy, wz) != MC_BLOCK_AIR) {
            mc_set_block(wx, wy, wz, MC_BLOCK_AIR);
            w->player.break_block = 0;
            return;
        }
    }
    w->player.break_block = 0;
}

void mc_place(MCWorld *w, int block_type) {
    float px = w->player.x, py = w->player.y + 1.6f, pz = w->player.z;
    float cx = cosf(w->player.yaw), sx = sinf(w->player.yaw);
    float cp = cosf(w->player.pitch), sp = sinf(w->player.pitch);
    float dx = sx * cp, dy = sp, dz = -cx * cp;
    float max_dist = 5.0f;
    int hx = 0, hy = 0, hz = 0;
    int previous_x = (int)floorf(px), previous_y = (int)floorf(py), previous_z = (int)floorf(pz);
    int found = 0;
    for (float t = 0; t < max_dist; t += 0.12f) {
        int wx = (int)floorf(px + dx * t);
        int wy = (int)floorf(py + dy * t);
        int wz = (int)floorf(pz + dz * t);
        if (mc_block_at(wx, wy, wz) != MC_BLOCK_AIR) {
            hx = previous_x; hy = previous_y; hz = previous_z; found = 1; break;
        }
        previous_x = wx; previous_y = wy; previous_z = wz;
    }
    if (found && !mc_point_inside_solid((float)hx + 0.5f, (float)hy, (float)hz + 0.5f))
        mc_set_block(hx, hy, hz, (uint8_t)block_type);
    w->player.place_block = 0;
}

void mc_world_update(MCWorld *w, double dt) {
    MCPlayer *p = &w->player;
    float fdt = (float)dt;

    p->vy -= 28.0f * fdt;
    if (p->vy < -55.0f) p->vy = -55.0f;

    if (p->on_ground) {
        p->vx *= 0.4f;
        p->vz *= 0.4f;
    }

    float nx = p->x + p->vx * fdt;
    float ny = p->y + p->vy * fdt;
    float nz = p->z + p->vz * fdt;

    p->on_ground = 0;
    if (!mc_point_inside_solid(nx, p->y, p->z)) p->x = nx; else p->vx = 0;
    if (!mc_point_inside_solid(p->x, ny, p->z)) p->y = ny; else p->vy = 0;
    if (!mc_point_inside_solid(p->x, p->y, nz)) p->z = nz; else p->vz = 0;

    if (mc_solid_at(p->x, p->y - 0.1f, p->z)) p->on_ground = 1;

    if (p->y < -15.0f) {
        p->x = 8.0f; p->y = 25.0f; p->z = 8.0f;
        p->vx = 0; p->vy = 0; p->vz = 0;
    }

    g_world = *w;
}

/* ---------------------------------------------------------------- */
/* Mesh generation.                                                 */
/* ---------------------------------------------------------------- */

static int mc_is_air(int wx, int wy, int wz) {
    return mc_block_at(wx, wy, wz) == MC_BLOCK_AIR;
}

static const int mc_face_dx[6] = {1, -1, 0, 0, 0, 0};
static const int mc_face_dy[6] = {0, 0, 1, -1, 0, 0};
static const int mc_face_dz[6] = {0, 0, 0, 0, 1, -1};
static const float mc_face_nx[6] = {1, -1, 0, 0, 0, 0};
static const float mc_face_ny[6] = {0, 0, 1, -1, 0, 0};
static const float mc_face_nz[6] = {0, 0, 0, 0, 1, -1};

/* Cube corner indices for each face (4 corners). */
static const int mc_face_corners[6][4] = {
    {1,5,6,2},   /* +x: right face */
    {0,3,7,4},   /* -x: left face */
    {3,2,6,7},   /* +y: top face */
    {0,4,5,1},   /* -y: bottom face */
    {4,7,6,5},   /* +z: front face */
    {0,1,2,3}    /* -z: back face */
};

/* Cube corner positions relative to block origin. */
static const EnVec3 mc_cube_corner[8] = {
    {0.0f, 0.0f, 0.0f},
    {1.0f, 0.0f, 0.0f},
    {1.0f, 1.0f, 0.0f},
    {0.0f, 1.0f, 0.0f},
    {0.0f, 0.0f, 1.0f},
    {1.0f, 0.0f, 1.0f},
    {1.0f, 1.0f, 1.0f},
    {0.0f, 1.0f, 1.0f},
};

size_t mc_build_mesh(const MCWorld *w, EnVertex3D *out, size_t capacity) {
    const MCPlayer *p = &g_world.player;
    int cx0 = (int)floorf((p->x - w->render_distance * MC_CHUNK_W) / (float)MC_CHUNK_W);
    int cz0 = (int)floorf((p->z - w->render_distance * MC_CHUNK_D) / (float)MC_CHUNK_D);
    int cx1 = (int)floorf((p->x + w->render_distance * MC_CHUNK_W) / (float)MC_CHUNK_W);
    int cz1 = (int)floorf((p->z + w->render_distance * MC_CHUNK_D) / (float)MC_CHUNK_D);

    size_t at = 0;

    for (int cz = cz0; cz <= cz1; ++cz) {
        for (int cx = cx0; cx <= cx1; ++cx) {
            MCChunk *chunk = mc_chunk_get(cx, cz);
            if (!chunk) chunk = mc_chunk_create(cx, cz, g_world.world_seed);
            if (!chunk) continue;

            for (int y = 0; y < MC_CHUNK_H; ++y) {
                for (int z = 0; z < MC_CHUNK_D; ++z) {
                    for (int x = 0; x < MC_CHUNK_W; ++x) {
                        int idx = (y * MC_CHUNK_D + z) * MC_CHUNK_W + x;
                        uint8_t block = chunk->blocks[idx];
                        if (block == MC_BLOCK_AIR) continue;

                        int wx = cx * MC_CHUNK_W + x;
                        int wy = y;
                        int wz = cz * MC_CHUNK_D + z;

                        for (int f = 0; f < 6; ++f) {
                            if (!mc_is_air(wx + mc_face_dx[f],
                                           wy + mc_face_dy[f],
                                           wz + mc_face_dz[f])) continue;
                            if (!out || at + 6 > capacity) continue;

                            uint32_t color = mc_block_color(block);
                            (void)color;
                            /* Two triangles per face: 0,1,2 and 0,2,3 */
                            const int *corners = mc_face_corners[f];
                            /* Triangle 1: corners[0], corners[1], corners[2] */
                            for (int i = 0; i < 3; ++i) {
                                EnVec3 pos = mc_cube_corner[corners[i]];
                                out[at].position = (EnVec3){
                                    (float)wx + pos.x,
                                    (float)wy + pos.y,
                                    (float)wz + pos.z
                                };
                                out[at].normal = (EnVec3){
                                    mc_face_nx[f], mc_face_ny[f], mc_face_nz[f]
                                };
                                at++;
                            }
                            /* Triangle 2: corners[0], corners[2], corners[3] */
                            int tri2[3] = {corners[0], corners[2], corners[3]};
                            for (int i = 0; i < 3; ++i) {
                                EnVec3 pos = mc_cube_corner[tri2[i]];
                                out[at].position = (EnVec3){
                                    (float)wx + pos.x,
                                    (float)wy + pos.y,
                                    (float)wz + pos.z
                                };
                                out[at].normal = (EnVec3){
                                    mc_face_nx[f], mc_face_ny[f], mc_face_nz[f]
                                };
                                at++;
                            }
                        }
                    }
                }
            }
        }
    }

    /* Return only initialized vertices. Returning the theoretical count here
     * made the Vulkan renderer read past the mesh buffer on real devices. */
    return at;
}

/* ---------------------------------------------------------------- */
/* Stable mobile voxel projection.                                  */
/* ---------------------------------------------------------------- */

static int mc_column_top(int wx, int wz, int *block) {
    for (int y = MC_CHUNK_H - 1; y >= 0; --y) {
        int b = mc_block_at(wx, y, wz);
        if (b != MC_BLOCK_AIR) {
            if (block) *block = b;
            return y;
        }
    }
    if (block) *block = MC_BLOCK_AIR;
    return -1;
}

static uint32_t mc_shade_color(uint32_t color, float amount) {
    uint32_t r = (color >> 16) & 255u;
    uint32_t g = (color >> 8) & 255u;
    uint32_t b = color & 255u;
    r = (uint32_t)((float)r * amount);
    g = (uint32_t)((float)g * amount);
    b = (uint32_t)((float)b * amount);
    if (r > 255u) r = 255u;
    if (g > 255u) g = 255u;
    if (b > 255u) b = 255u;
    return 0xff000000u | (r << 16) | (g << 8) | b;
}

static void mc_draw_column(const MCWorld *w, int wx, int wz, float focal, float horizon) {
    const MCPlayer *p = &w->player;
    float dx = (float)wx + 0.5f - p->x;
    float dz = (float)wz + 0.5f - p->z;
    float sy = sinf(p->yaw), cy = cosf(p->yaw);
    float view_x = dx * cy + dz * sy;
    float view_z = dx * sy - dz * cy;
    int block;
    int top;
    float size, sx, top_y, side_y;
    uint32_t color;

    if (view_z < 0.65f || view_z > 28.0f)
        return;
    top = mc_column_top(wx, wz, &block);
    if (top < 0)
        return;
    size = focal / view_z;
    if (size < 2.0f) size = 2.0f;
    if (size > (float)screen_h * 0.48f) size = (float)screen_h * 0.48f;
    sx = (float)screen_w * 0.5f + view_x * focal / view_z;
    top_y = horizon - ((float)top + 1.0f - (p->y + 1.6f)) * focal / view_z;
    side_y = top_y + size * 0.22f;
    if (sx + size < 0.0f || sx - size > (float)screen_w ||
        side_y > (float)screen_h || side_y + size < 0.0f)
        return;

    color = mc_block_color(block);
    /* A dark side plus a bright top reads as a voxel without invoking the
     * unstable corridor shader or allocating a giant triangle mesh. */
    rect(sx - size * 0.52f, side_y, size * 1.04f, size * 0.82f,
         mc_shade_color(color, 0.72f));
    rect(sx - size * 0.50f, top_y, size, size * 0.28f,
         mc_shade_color(color, 1.18f));
}

void mc_draw_world(const MCWorld *w) {
    float sw = screen_w > 0 ? (float)screen_w : 1.0f;
    float sh = screen_h > 0 ? (float)screen_h : 1.0f;
    float focal = fmaxf(180.0f, fminf(sw, sh) * 0.82f);
    float horizon = sh * 0.48f + w->player.pitch * focal;
    int px = (int)floorf(w->player.x);
    int pz = (int)floorf(w->player.z);
    if (horizon < 0.0f) horizon = 0.0f;
    if (horizon > sh) horizon = sh;

    rect(0.0f, 0.0f, sw, sh, 0xffebce87u);
    rect(0.0f, horizon, sw, sh - horizon, 0xff238e6bu);
    circle(sw * 0.82f, sh * 0.16f, fmaxf(18.0f, sh * 0.045f), 0xff82e0ffu);

    /* Painter's order, far to near. A bounded 37x37 area keeps old phones smooth. */
    for (int d = 18; d >= 0; --d) {
        if (d == 0) {
            mc_draw_column(w, px, pz, focal, horizon);
            continue;
        }
        for (int x = -d; x <= d; ++x) {
            mc_draw_column(w, px + x, pz - d, focal, horizon);
            mc_draw_column(w, px + x, pz + d, focal, horizon);
        }
        for (int z = -d + 1; z < d; ++z) {
            mc_draw_column(w, px - d, pz + z, focal, horizon);
            mc_draw_column(w, px + d, pz + z, focal, horizon);
        }
    }
}

/* ---------------------------------------------------------------- */
/* HUD drawing.                                                     */
/* ---------------------------------------------------------------- */

void mc_draw_hud(const MCWorld *w) {
    (void)w;
    int sw = screen_w, sh = screen_h;
    int cx = sw / 2, cy = sh / 2;
    float control_r = fmaxf(30.0f, (float)sh * 0.065f);
    uint32_t white = 0xffffffffu;
    uint32_t shade = 0x88303030u;

    line(cx - 14, cy, cx + 14, cy, 2.0f, white);
    line(cx, cy - 14, cx, cy + 14, 2.0f, white);
    rect(cx - 2, cy - 2, 4, 4, white);

    /* Visible mobile controls: drag left to walk; drag the world to look. */
    circle((float)sw * 0.14f, (float)sh * 0.78f, control_r * 1.35f, shade);
    ring((float)sw * 0.14f, (float)sh * 0.78f, control_r * 1.35f, 3.0f, white);
    circle((float)sw * 0.70f, (float)sh * 0.82f, control_r, shade);
    ring((float)sw * 0.70f, (float)sh * 0.82f, control_r, 3.0f, white);
    line((float)sw * 0.70f - 12.0f, (float)sh * 0.82f,
         (float)sw * 0.70f + 12.0f, (float)sh * 0.82f, 4.0f, white);
    circle((float)sw * 0.86f, (float)sh * 0.82f, control_r, shade);
    ring((float)sw * 0.86f, (float)sh * 0.82f, control_r, 3.0f, white);
    rect((float)sw * 0.86f - 10.0f, (float)sh * 0.82f - 10.0f, 20.0f, 20.0f, white);
}
