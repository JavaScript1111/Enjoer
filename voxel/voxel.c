/*
 * voxel.c - Cubic Battle 4: Voxel.
 *
 * A new 3D game built 100% on the original Cubic Battle 4: same characters
 * (Azum, Astra, Santa, Ordinary, Ebuc Elf, Zombie Azum), same punch/dash/super
 * combat, best-of-3 rounds, lobby -> battle, CB4 assets (portraits, SFX,
 * lobby + Azum-vs-Astra tracks). Voxel world rendered with the CB4-style
 * software rasterizer (PC) / Vulkan fullscreen upload (Android, see
 * android_main.c).
 *
 * UI text is English/ASCII (CB4 PC UI is also bilingual-ish; keeps the
 * built-in 5x7 font small).
 */
#include "sw3d.h"
#include "voxel.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

/* ---------------- config ---------------- */
#define VW 640
#define VH 360
#define WORLD 44            /* grid is WORLD x WORLD x 10 */
#define WMAXH 10
#define ARENA_INNER 19      /* walkable radius */
#define GRAV 22.0f
#define MOVE_SPEED 4.6f
#define DASH_SPEED 8.2f
#define JUMP_V 7.6f
#define REACH 2.15f
#define MAX_PARTICLES 160
#define MAX_POPUPS 24

/* ---------------- block ids ---------------- */
enum { B_AIR, B_GRASS, B_DIRT, B_STONE, B_LOG, B_LEAVES, B_SAND, B_LAVA, B_OBSIDIAN, B_PLANKS };

/* ---------------- fighters ---------------- */
typedef struct {
    const char *name;
    const char *portrait;   /* file in assets/textures */
    uint32_t body;
    int slot;
} FighterDef;

static const FighterDef DEFS[6] = {
    { "AZUM",     "portrait_azum.png", 0xFFE2820Fu, 0 },
    { "ASTRA",    "portrait_astra.png", 0xFF3BA7E2u, 1 },
    { "SANTA",    "portrait_santa.png", 0xFFD23B3Bu, 2 },
    { "ORDINARY", "portrait_ordinary.png", 0xFF8A8F98u, 3 },
    { "EBUC",     "portrait_ebuc.png", 0xFF3BD27Au, 4 },
    { "ZOMBIE",   "portrait_zombie.png", 0xFF5BA83Bu, 5 },
};

typedef struct {
    float x, y, z;
    float vy;
    float yaw;             /* degrees, 0 = +z */
    float hp;
    float super_;
    float punchCd, punchAnim;
    float dashT, dashCd;
    float stun;
    float walkPhase;
    int faceSlot;
    uint32_t body;
    const char *name;
    int isAI;
    int swingId;           /* increments each punch land/air */
} Fighter;

/* ---------------- state ---------------- */
enum { PHASE_MENU, PHASE_INTRO, PHASE_FIGHT, PHASE_ROUND_END, PHASE_MATCH_END };

typedef struct {
    float x, y, z, vx, vy, vz, life, size;
    uint32_t color;
} Particle;

typedef struct {
    float x, y, z, age;
    char text[24];
    uint32_t color;
} Popup;

static Sw3d g;
static char gAssets[512];
static uint8_t gWorld[WORLD][WMAXH][WORLD];
static float gHeight[WORLD][WORLD];
static Fighter gPlayer, gAI;
static Particle gParticles[MAX_PARTICLES];
static Popup gPopups[MAX_POPUPS];
static int gPhase = PHASE_MENU;
static float gPhaseT = 0, gRoundT = 0, gAnnounceT = 0, gHitFlash = 0, gShake = 0, gMenuOrbit = 0;
static int gRoundNum = 1, gWinsP = 0, gWinsA = 0;
static char gAnnounce[64] = "";
static int gSelected = 0;
static int gTouchButtons = 0;
static float gJoyX = 0, gJoyY = 0; /* virtual joystick, -1..1 */
static int gJoyId = -1, gLookId = -1;
static float gLookLastX = 0, gLookLastY = 0;
static float gJoyAnchorX = 0, gJoyAnchorY = 0;
static float gCamYaw = 0, gCamPitch = -14;
static float gPlayerYawLerp = 0;
static int gCombo = 0;
static float gComboT = 0;
static float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }
static uint32_t gTimeMs = 0;

static int keyWASD[256];
static int gQuitRequested = 0;
static int keyJump, keyDash, keySuper;
static int mouseL;
static float mouseDX, mouseDY;
static float mouseAbsX = -1, mouseAbsY = -1;
static int mouseClickX = -1, mouseClickY = -1; /* one-shot click for menus (render px) */

static uint32_t gAudioEvent = 0; /* 1 punch_hit, 2 swing, 3 dash, 4 super, 5 ko, 6 click, 7 intro, 8 victory, 9 defeat, 10 hurt */

static uint32_t xsState = 0x9E3779B9u;
static uint32_t xs32(void) {
    uint32_t x = xsState;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    xsState = x; return x;
}
static float hash2f(int x, int z, uint32_t seed) {
    uint32_t h = (uint32_t)x * 374761393u + (uint32_t)z * 668265263u + seed * 2246822519u;
    h = (h ^ (h >> 13)) * 1274126177u;
    h ^= h >> 16;
    return (float)(h & 0xFFFFFF) / (float)0xFFFFFF;
}
static float vnoise(float x, float z, uint32_t seed) {
    int xi = (int)floorf(x), zi = (int)floorf(z);
    float xf = x - xi, zf = z - zi;
    float u = xf * xf * (3 - 2 * xf), v = zf * zf * (3 - 2 * zf);
    float a = hash2f(xi, zi, seed), b = hash2f(xi + 1, zi, seed);
    float c = hash2f(xi, zi + 1, seed), d = hash2f(xi + 1, zi + 1, seed);
    return a + (b - a) * u + (c - a) * v + (a - b - c + d) * u * v;
}
static float fbm2(float x, float z, uint32_t seed) {
    return vnoise(x * 0.16f, z * 0.16f, seed) * 0.62f
         + vnoise(x * 0.34f, z * 0.34f, seed + 99) * 0.28f
         + vnoise(x * 0.72f, z * 0.72f, seed + 7) * 0.10f;
}

/* ---------------- world ---------------- */
static void worldGen(uint32_t seed) {
    gHeight[0][0] = 0;
    for (int z = 0; z < WORLD; z++) for (int x = 0; x < WORLD; x++) {
        float edge = 999.0f, cx = x - (WORLD - 1) * 0.5f, cz = z - (WORLD - 1) * 0.5f;
        float dc = sqrtf(cx * cx + cz * cz);
        /* island: raise the middle, fall off to the edges */
        float island = clampf(1.0f - (dc - 13.0f) / 7.0f, 0.0f, 1.0f);
        float base = 2.0f + fbm2(x, z, seed) * 4.5f;
        int h = (int)(base * island + 0.5f);
        if (h < 0) h = 0;
        if (dc < 6.0f) h = 3; /* flat arena centre */
        gHeight[x][z] = (float)h;
    }
    memset(gWorld, B_AIR, sizeof(gWorld));
    for (int z = 0; z < WORLD; z++) for (int x = 0; x < WORLD; x++) {
        int h = (int)gHeight[x][z];
        for (int y = 0; y <= h && y < WMAXH; y++) {
            if (y == h) gWorld[x][y][z] = (gHeight[x][z] > 4.5f) ? B_SAND : B_GRASS;
            else if (y > h - 3) gWorld[x][y][z] = B_DIRT;
            else gWorld[x][y][z] = B_STONE;
        }
    }
    /* obsidian arena wall ring */
    for (int i = 0; i < WORLD; i++) {
        for (int w = 0; w <= 1; w++) {
            int ring[2][2] = { { i, w }, { i, WORLD - 1 - w } };
            int ring2[2][2] = { { w, i }, { WORLD - 1 - w, i } };
            for (int k = 0; k < 2; k++) {
                int ax = ring[k][0], az = ring[k][1];
                int bx = ring2[k][0], bz = ring2[k][1];
                for (int y = 0; y <= 6; y++) {
                    if (y < WMAXH && gWorld[ax][y][az] != B_AIR) gWorld[ax][y][az] = B_OBSIDIAN;
                    else if (y < WMAXH) gWorld[ax][y][az] = B_OBSIDIAN;
                    if (y < WMAXH && gWorld[bx][y][bz] != B_AIR) gWorld[bx][y][bz] = B_OBSIDIAN;
                    else if (y < WMAXH) gWorld[bx][y][bz] = B_OBSIDIAN;
                }
            }
        }
    }
    /* a couple of decorative lava pools */
    xsState = seed ^ 0xABCDEF;
    for (int t = 0; t < 2; t++) {
        int lx = 8 + (int)(xs32() % 28), lz = 8 + (int)(xs32() % 28);
        float dc = sqrtf((float)(lx - 22) * (lx - 22) + (float)(lz - 22) * (lz - 22));
        if (dc < 8.0f) continue;
        for (int dz = -2; dz <= 2; dz++) for (int dx = -2; dx <= 2; dx++) {
            if (dx * dx + dz * dz > 5) continue;
            int px = lx + dx, pz = lz + dz;
            if (px < 0 || pz < 0 || px >= WORLD || pz >= WORLD) continue;
            int h = (int)gHeight[px][pz];
            if (h < WMAXH) gWorld[px][h][pz] = B_LAVA;
        }
    }
    /* trees */
    for (int t = 0; t < 16; t++) {
        int tx = 3 + (int)(xs32() % (WORLD - 6)), tz = 3 + (int)(xs32() % (WORLD - 6));
        float dc = sqrtf((float)(tx - 22) * (tx - 22) + (float)(tz - 22) * (tz - 22));
        if (dc < 7.0f) continue;
        int base = (int)gHeight[tx][tz];
        if (gWorld[tx][base][tz] != B_GRASS) continue;
        int th = 3 + (int)(xs32() % 2);
        for (int y = 1; y <= th && base + y < WMAXH; y++) gWorld[tx][base + y][tz] = B_LOG;
        int top = base + th;
        for (int dy = -1; dy <= 1; dy++) for (int dz = -2; dz <= 2; dz++) for (int dx = -2; dx <= 2; dx++) {
            int px = tx + dx, py = top + dy + 1, pz = tz + dz;
            if (px < 0 || pz < 0 || py >= WMAXH) continue;
            if (dx * dx + dz * dz + dy * dy * 2 > 5) continue;
            if (gWorld[px][py][pz] == B_AIR) gWorld[px][py][pz] = B_LEAVES;
        }
    }
}

static int blockSolid(int x, int y, int z) {
    if (x < 0 || z < 0 || x >= WORLD || z >= WORLD) return 1;
    if (y < 0) return 1;
    if (y >= WMAXH) return 0;
    return gWorld[x][y][z] != B_AIR;
}
static int blockClimbable(int x, int y, int z) {
    return !blockSolid(x, y, z) && blockSolid(x, y - 1, z);
}

/* ---------------- fighters ---------------- */
static void fighterReset(Fighter *f, int defIdx, int isAI, float x, float z) {
    memset(f, 0, sizeof(*f));
    const FighterDef *d = &DEFS[defIdx];
    f->name = d->name;
    f->faceSlot = d->slot;
    f->body = d->body;
    f->isAI = isAI;
    f->hp = 100.0f;
    f->super_ = isAI ? 25.0f : 25.0f;
    f->x = x; f->z = z;
    f->y = gHeight[(int)(x + WORLD / 2)][(int)(z + WORLD / 2)] + 1.0f;
    f->yaw = isAI ? 180.0f : 0.0f;
    /* counterpart faces the opponent */
    if (isAI) f->yaw = 180.0f; else f->yaw = 0.0f;
}

/* ---------------- particles & popups ---------------- */
static void spawnParticle(float x, float y, float z, float vx, float vy, float vz, float life, float size, uint32_t color) {
    for (int i = 0; i < MAX_PARTICLES; i++) {
        if (gParticles[i].life > 0) continue;
        gParticles[i] = (Particle){ x, y, z, vx, vy, vz, life, size, color };
        return;
    }
}
static void burstParticles(v3 at, int count, uint32_t color) {
    for (int i = 0; i < count; i++) {
        float ang = (float)(xs32() % 360) * 0.01745f;
        float up = (float)(xs32() % 100) / 100.0f * 4.5f + 1.0f;
        float spd = 1.5f + (float)(xs32() % 100) / 100.0f * 3.5f;
        spawnParticle(at.x, at.y, at.z, cosf(ang) * spd, up, sinf(ang) * spd, 0.7f + (xs32() % 50) / 100.0f, 0.09f + (xs32() % 30) / 400.0f, color);
    }
}
static void updateParticles(float dt) {
    for (int i = 0; i < MAX_PARTICLES; i++) {
        Particle *p = &gParticles[i];
        if (p->life <= 0) continue;
        p->life -= dt;
        p->vy -= 12.0f * dt;
        p->x += p->vx * dt; p->y += p->vy * dt; p->z += p->vz * dt;
    }
}
static void spawnPopup(float x, float y, float z, const char *text, uint32_t color) {
    for (int i = 0; i < MAX_POPUPS; i++) {
        if (gPopups[i].age < 1.6f) continue;
        gPopups[i].x = x; gPopups[i].y = y; gPopups[i].z = z;
        gPopups[i].age = 0;
        snprintf(gPopups[i].text, sizeof(gPopups[i].text), "%s", text);
        gPopups[i].color = color;
        return;
    }
}
static void updatePopups(float dt) {
    for (int i = 0; i < MAX_POPUPS; i++) if (gPopups[i].age < 1.6f) gPopups[i].age += dt;
}

/* ---------------- combat ---------------- */
static float angleDiffDeg(float a, float b) {
    float d = fmodf(a - b + 540.0f, 360.0f) - 180.0f;
    return d;
}

static void fighterDamage(Fighter *victim, Fighter *attacker, float dmg, float knock, int fromSuper) {
    victim->hp -= dmg;
    if (victim->hp < 0) victim->hp = 0;
    /* knockback away from attacker */
    float dx = victim->x - attacker->x, dz = victim->z - attacker->z;
    float len = sqrtf(dx * dx + dz * dz);
    if (len < 0.01f) { dx = 0.7f; dz = 0.7f; len = 1.0f; }
    victim->x += (dx / len) * knock * 0.12f;
    victim->z += (dz / len) * knock * 0.12f;
    victim->vy = fromSuper ? 4.5f : 2.0f;
    victim->stun = fromSuper ? 0.5f : 0.22f;
    attacker->super_ += fromSuper ? 0.0f : 11.0f;
    victim->super_ += 7.0f;
    if (attacker->super_ > 100) attacker->super_ = 100;
    if (victim->super_ > 100) victim->super_ = 100;
    /* juice */
    v3 hit = { (victim->x + attacker->x) * 0.5f, victim->y + 1.2f, (victim->z + attacker->z) * 0.5f };
    burstParticles(hit, fromSuper ? 26 : 10, fromSuper ? 0xFFFFB03Bu : 0xFFFFF3A0u);
    char buf[16];
    snprintf(buf, sizeof(buf), "-%d", (int)dmg);
    spawnPopup(victim->x, victim->y + 2.15f, victim->z, buf, fromSuper ? 0xFFFF6A00u : 0xFFFFFFFFu);
    gShake = fmaxf(gShake, fromSuper ? 0.55f : 0.22f);
    gAudioEvent = 1;
    if (victim->hp <= 0.0f) gAudioEvent = 5;
}

static int tryPunch(Fighter *att, Fighter *opp) {
    if (att->punchCd > 0 || att->stun > 0) return 0;
    att->punchCd = 0.42f;
    att->punchAnim = 0.26f;
    att->swingId++;
    /* hit test in a forward arc */
    float dx = opp->x - att->x, dz = opp->z - att->z;
    float dist = sqrtf(dx * dx + dz * dz);
    if (dist < REACH + 0.45f) {
        float targetYaw = atan2f(dx, dz) * 57.29577951f;
        float diff = angleDiffDeg(targetYaw, att->yaw);
        if (fabsf(diff) < 72.0f) {
            float dmg = 8.0f + (float)(xs32() % 50) / 10.0f;
            if (gCombo >= 2) dmg += 2.0f;      /* combo bonus */
            fighterDamage(opp, att, dmg, 5.0f, 0);
            gCombo++; gComboT = 0.9f;
            return 1;
        }
    }
    gAudioEvent = 2; /* whoosh */
    return 0;
}

static int tryDash(Fighter *f) {
    if (f->dashCd > 0 || f->stun > 0) return 0;
    f->dashT = 0.30f;
    f->dashCd = 2.1f;
    f->super_ += 5.0f;
    if (f->super_ > 100) f->super_ = 100;
    gAudioEvent = 3;
    return 1;
}

static int trySuper(Fighter *f, Fighter *opp) {
    if (f->super_ < 100.0f || f->stun > 0) return 0;
    f->super_ = 0;
    f->punchCd = 0.6f;
    gShake = fmaxf(gShake, 0.75f);
    gAudioEvent = 4;
    float dx = opp->x - f->x, dz = opp->z - f->z;
    float dist = sqrtf(dx * dx + dz * dz);
    burstParticles((v3){ f->x, f->y + 1.1f, f->z }, 40, 0xFF6AE2FFu);
    if (dist < 3.4f) fighterDamage(opp, f, 24.0f, 10.0f, 1);
    return 1;
}

/* ---------------- physics ---------------- */
float gMoveX, gMoveZ, gAIX, gAIZ;

/* Resolve one vertical axis after integration. */
static void resolveVertical(Fighter *f, float dy) {
    float hw = 0.34f, hTop = 1.78f;
    int minX = (int)floorf(f->x - hw + WORLD / 2.0f), maxX = (int)floorf(f->x + hw + WORLD / 2.0f);
    int minY = (int)floorf(f->y), maxY = (int)floorf(f->y + hTop);
    int minZ = (int)floorf(f->z - hw + WORLD / 2.0f), maxZ = (int)floorf(f->z + hw + WORLD / 2.0f);
    for (int gy = minY; gy <= maxY; gy++) for (int gz = minZ; gz <= maxZ; gz++) for (int gx = minX; gx <= maxX; gx++) {
        if (!blockSolid(gx - WORLD / 2, gy, gz - WORLD / 2)) continue;
        if (dy > 0) { f->y = (float)gy - hTop - 0.001f; f->vy = 0; return; }
        f->y = (float)gy + 1.0f; f->vy = 0; return;
    }
}

/* Resolve horizontal axes against voxel blocks; call after integrating x/z. */
static void resolveHorizontal(Fighter *f, int axis) {
    float hw = 0.34f, hTop = 1.78f;
    int minY = (int)floorf(f->y + 0.001f), maxY = (int)floorf(f->y + hTop - 0.001f);
    int minX = (int)floorf(f->x - hw + WORLD / 2.0f), maxX = (int)floorf(f->x + hw + WORLD / 2.0f);
    int minZ = (int)floorf(f->z - hw + WORLD / 2.0f), maxZ = (int)floorf(f->z + hw + WORLD / 2.0f);
    for (int gy = minY; gy <= maxY; gy++) for (int gz = minZ; gz <= maxZ; gz++) for (int gx = minX; gx <= maxX; gx++) {
        if (!blockSolid(gx - WORLD / 2, gy, gz - WORLD / 2)) continue;
        float bx0 = (float)(gx - WORLD / 2), bx1 = bx0 + 1.0f;
        float bz0 = (float)(gz - WORLD / 2), bz1 = bz0 + 1.0f;
        if (axis == 0) {
            /* pushed from which side? compare centers */
            float bcx = (bx0 + bx1) * 0.5f, pcx = f->x;
            if (pcx < bcx) f->x = bx0 - hw - 0.001f; else f->x = bx1 + hw + 0.001f;
        } else {
            float bcz = (bz0 + bz1) * 0.5f, pcz = f->z;
            if (pcz < bcz) f->z = bz0 - hw - 0.001f; else f->z = bz1 + hw + 0.001f;
        }
        return;
    }
}

static void fighterPhysics(Fighter *f, float dt) {
    f->punchCd -= dt; f->punchAnim -= dt; f->dashT -= dt; f->dashCd -= dt; f->stun -= dt;
    float mx = f->isAI ? gAIX : gMoveX;
    float mz = f->isAI ? gAIZ : gMoveZ;
    float len = sqrtf(mx * mx + mz * mz);
    float spd = (f->dashT > 0) ? DASH_SPEED : MOVE_SPEED;
    if (f->stun > 0.0f) { mx = 0; mz = 0; len = 0; spd = 0; }
    if (len > 0.01f) {
        mx /= len; mz /= len;
        f->x += mx * spd * dt;
        f->z += mz * spd * dt;
        f->walkPhase += spd * dt * 2.6f;
    } else if (f->dashT > 0.0f) {
        float yr = f->yaw * 0.0174533f;
        f->x += sinf(yr) * DASH_SPEED * dt;
        f->z += cosf(yr) * DASH_SPEED * dt;
    }
    resolveHorizontal(f, 0);
    resolveHorizontal(f, 1);
    f->vy -= GRAV * dt;
    f->y += f->vy * dt;
    resolveVertical(f, f->vy);
}

static void updateAI(Fighter *ai, Fighter *pl, float dt) {
    float dx = pl->x - ai->x, dz = pl->z - ai->z;
    float dist = sqrtf(dx * dx + dz * dz);
    ai->yaw = atan2f(dx, dz) * 57.29577951f;
    gAIX = 0; gAIZ = 0;
    if (ai->stun > 0) return;
    if (dist > 1.7f) { gAIX = dx / (dist + 0.001f); gAIZ = dz / (dist + 0.001f); }
    /* jump over obstacles / to reach higher ground */
    float aheadX = ai->x + (dx / (dist + 0.001f)) * 1.2f;
    float aheadZ = ai->z + (dz / (dist + 0.001f)) * 1.2f;
    int gx = (int)floorf(aheadX + WORLD / 2.0f), gz = (int)floorf(aheadZ + WORLD / 2.0f);
    int gy = (int)floorf(ai->y);
    if (blockSolid(gx - WORLD / 2, gy, gz - WORLD / 2) || blockSolid(gx - WORLD / 2, gy + 1, gz - WORLD / 2)) {
        if (ai->vy == 0.0f) ai->vy = JUMP_V * 0.85f;
    }
    if (dist < 2.3f && ai->punchCd <= 0.0f) {
        if ((xs32() % 100) < 55) tryPunch(ai, pl);
    }
    if (ai->dashCd <= 0.0f && dist > 6.0f && (xs32() % 100) < 3) tryDash(ai);
    if (ai->super_ >= 100.0f && dist < 3.2f) trySuper(ai, pl);
    (void)dt;
}

/* ---------------- input & flow ---------------- */
static void startMatch(void) {
    gWinsP = 0; gWinsA = 0; gRoundNum = 1;
    int aiDef = (gSelected + 1) % 6;
    fighterReset(&gPlayer, gSelected, 0, -4.5f, 0.0f);
    fighterReset(&gAI, aiDef, 1, 4.5f, 0.0f);
    gPlayer.yaw = 90.0f;  /* face +x */
    gAI.yaw = 270.0f;
    gCamYaw = 90.0f; gCamPitch = -12.0f;
    gRoundT = 60.0f; gPhase = PHASE_INTRO; gPhaseT = 0.0f;
    snprintf(gAnnounce, sizeof(gAnnounce), "ROUND %d", gRoundNum);
    gAnnounceT = 1.6f;
    gAudioEvent = 7;
    gCombo = 0;
}

static void startRound(void) {
    int aiDef = (gSelected + 1) % 6;
    fighterReset(&gPlayer, gSelected, 0, -4.5f, 0.0f);
    fighterReset(&gAI, aiDef, 1, 4.5f, 0.0f);
    gPlayer.yaw = 90.0f; gAI.yaw = 270.0f;
    gCamYaw = 90.0f; gCamPitch = -12.0f;
    gRoundT = 60.0f; gPhase = PHASE_INTRO; gPhaseT = 0.0f;
    snprintf(gAnnounce, sizeof(gAnnounce), "ROUND %d", gRoundNum);
    gAnnounceT = 1.4f;
    gAudioEvent = 7;
    gCombo = 0;
}

static void endRound(int playerWon) {
    if (playerWon) { gWinsP++; snprintf(gAnnounce, sizeof(gAnnounce), "K.O.!"); }
    else { gWinsA++; snprintf(gAnnounce, sizeof(gAnnounce), "K.O.!"); }
    gAnnounceT = 1.8f;
    gPhase = PHASE_ROUND_END;
    gPhaseT = 0.0f;
    gShake = fmaxf(gShake, 0.5f);
}

static void updateMenuClick(int cx, int cy) {
    /* portrait slots: 6 x 96px, y in [118, 244] */
    int x0 = (VW - 6 * 96) / 2;
    for (int i = 0; i < 6; i++) {
        int px = x0 + i * 96;
        if (cx >= px + 4 && cx < px + 92 && cy >= 118 && cy < 244) {
            if (gSelected != i) { gSelected = i; gAudioEvent = 6; }
            return;
        }
    }
    /* TO BATTLE button: centered, y in [300, 334] */
    int bx = (VW - 220) / 2;
    if (cx >= bx && cx < bx + 220 && cy >= 300 && cy < 334) {
        gAudioEvent = 6;
        startMatch();
    }
}

static void updateMatchEndClick(int cx, int cy) {
    int bx1 = (VW - 170) / 2 - 90, bx2 = (VW - 170) / 2 + 100;
    if (cy >= 300 && cy < 330) {
        if (cx >= bx1 && cx < bx1 + 170) { gAudioEvent = 6; startMatch(); }
        else if (cx >= bx2 && cx < bx2 + 170) { gAudioEvent = 6; gPhase = PHASE_MENU; }
    }
}

static void computeMoveInput(void) {
    float fwd = 0, side = 0;
    if (keyWASD[VKEY_W]) fwd += 1;
    if (keyWASD[VKEY_S]) fwd -= 1;
    if (keyWASD[VKEY_D]) side += 1;
    if (keyWASD[VKEY_A]) side -= 1;
    /* virtual joystick contributes too */
    fwd += gJoyY;   /* joystick up = forward */
    side += gJoyX;
    float yr = gCamYaw * 0.0174533f;
    float fx = sinf(yr), fz = cosf(yr);
    float rx = cosf(yr), rz = -sinf(yr);
    gMoveX = fx * fwd + rx * side;
    gMoveZ = fz * fwd + rz * side;
}

static void updateGameImpl(float dt);
static void updateGame(float dt) {
    /* deltas are consumed inside; always cleared here afterwards */
    updateGameImpl(dt);
    mouseDX = 0; mouseDY = 0;
}
static void updateGameImpl(float dt) {
    gPhaseT += dt;
    if (gHitFlash > 0) gHitFlash -= dt * 1.6f;
    if (gShake > 0) gShake -= dt * 1.9f;
    if (gAnnounceT > 0) gAnnounceT -= dt;
    if (gComboT > 0) { gComboT -= dt; if (gComboT <= 0) gCombo = 0; }

    if (gPhase == PHASE_MENU) {
        mouseDX = 0; mouseDY = 0;
        gMenuOrbit += dt * 0.16f;
        if (mouseClickX >= 0) { updateMenuClick(mouseClickX, mouseClickY); mouseClickX = -1; }
        return;
    }

    switch (gPhase) {
        case PHASE_INTRO: {
            gPlayer.vy -= GRAV * dt; gPlayer.y += gPlayer.vy * dt; resolveVertical(&gPlayer, gPlayer.vy);
            gAI.vy -= GRAV * dt; gAI.y += gAI.vy * dt; resolveVertical(&gAI, gAI.vy);
            if (gPhaseT > 1.5f) { snprintf(gAnnounce, sizeof(gAnnounce), "FIGHT!"); gAnnounceT = 0.8f; gPhase = PHASE_FIGHT; gRoundT = 60.0f; }
            mouseDX = 0; mouseDY = 0;
            return;
        }
        case PHASE_FIGHT: {
            computeMoveInput();
            /* mouse look */
            gCamYaw += mouseDX * 0.14f;
            gCamPitch += mouseDY * 0.14f;
            gCamPitch = clampf(gCamPitch, -58.0f, 62.0f);
            gPlayer.yaw = gCamYaw;
            /* actions */
            if (mouseL) { tryPunch(&gPlayer, &gAI); mouseL = 0; }
            if (keyDash) { tryDash(&gPlayer); keyDash = 0; }
            if (keySuper) { trySuper(&gPlayer, &gAI); keySuper = 0; }
            if (keyJump && gPlayer.vy == 0.0f) { gPlayer.vy = JUMP_V; keyJump = 0; }
            /* AI */
            updateAI(&gAI, &gPlayer, dt);
            /* physics */
            fighterPhysics(&gPlayer, dt);
            fighterPhysics(&gAI, dt);
            updateParticles(dt);
            updatePopups(dt);
            /* round timer */
            gRoundT -= dt;
            if (gAI.hp <= 0.0f) { endRound(1); return; }
            if (gPlayer.hp <= 0.0f) { endRound(0); return; }
            if (gRoundT <= 0.0f) {
                snprintf(gAnnounce, sizeof(gAnnounce), "TIME!");
                gAnnounceT = 1.6f;
                gPhase = PHASE_ROUND_END; gPhaseT = 0.0f;
                if (gPlayer.hp >= gAI.hp) gWinsP++; else gWinsA++;
            }
            return;
        }
        case PHASE_ROUND_END: {
            gPlayer.vy -= GRAV * dt; gPlayer.y += gPlayer.vy * dt; resolveVertical(&gPlayer, gPlayer.vy);
            gAI.vy -= GRAV * dt; gAI.y += gAI.vy * dt; resolveVertical(&gAI, gAI.vy);
            updateParticles(dt);
            updatePopups(dt);
            if (gPhaseT > 2.3f) {
                if (gWinsP >= 2 || gWinsA >= 2) {
                    gPhase = PHASE_MATCH_END; gPhaseT = 0.0f;
                    snprintf(gAnnounce, sizeof(gAnnounce), gWinsP >= 2 ? "VICTORY" : "DEFEAT");
                    gAudioEvent = gWinsP >= 2 ? 8 : 9;
                } else {
                    gRoundNum++;
                    startRound();
                }
            }
            return;
        }
        case PHASE_MATCH_END: {
            updateParticles(dt);
            if (mouseClickX >= 0) { updateMatchEndClick(mouseClickX, mouseClickY); mouseClickX = -1; }
            return;
        }
        default: break;
    }
}

/* ---------------- rendering ---------------- */
v3 gCamPos = { 0, 0, 0 };

static void drawWorld(void) {
    for (int gx = 0; gx < WORLD; gx++) for (int gz = 0; gz < WORLD; gz++) {
        for (int gy = 0; gy < WMAXH; gy++) {
            uint8_t b = gWorld[gx][gy][gz];
            if (b == B_AIR) continue;
            float x = (float)(gx - WORLD / 2), y = (float)gy, z = (float)(gz - WORLD / 2);
            int isLava = (b == B_LAVA);
            int topHere = ((int)gHeight[gx][gz] == gy);
            int baseTile;
            switch (b) {
                case B_GRASS: baseTile = topHere ? TILE_GRASS_TOP : (gy >= (int)gHeight[gx][gz] - 2 ? TILE_GRASS_SIDE : TILE_DIRT); break;
                case B_DIRT: baseTile = TILE_DIRT; break;
                case B_STONE: baseTile = TILE_STONE; break;
                case B_LOG: baseTile = TILE_LOG_SIDE; break;
                case B_LEAVES: baseTile = TILE_LEAVES; break;
                case B_SAND: baseTile = TILE_SAND; break;
                case B_LAVA: baseTile = TILE_LAVA; break;
                default: baseTile = TILE_OBSIDIAN; break;
            }
            if (!blockSolid(gx + 1, gy, gz)) sw3d_voxel_face(&g, 0, baseTile, x + 1, y, z, x + 1, y + 1, z + 1, 0, 0xFFFFFFFFu, isLava ? 1.18f : 0.76f, 0.0f);
            if (!blockSolid(gx - 1, gy, gz)) sw3d_voxel_face(&g, 0, baseTile, x, y, z, x, y + 1, z + 1, 1, 0xFFFFFFFFu, isLava ? 1.18f : 0.76f, 0.0f);
            if (!blockSolid(gx, gy + 1, gz)) {
                int t = (b == B_GRASS) ? TILE_GRASS_TOP : (b == B_LOG) ? TILE_LOG_TOP : baseTile;
                sw3d_voxel_face(&g, 0, t, x, y + 1, z, x + 1, y + 1, z + 1, 2, 0xFFFFFFFFu, isLava ? 1.25f : 1.0f, 0.0f);
            }
            if (!blockSolid(gx, gy - 1, gz)) sw3d_voxel_face(&g, 0, b == B_GRASS ? TILE_DIRT : baseTile, x, y, z, x + 1, y, z + 1, 3, 0xFFFFFFFFu, 0.45f, 0.0f);
            if (!blockSolid(gx, gy, gz + 1)) sw3d_voxel_face(&g, 0, baseTile, x, y, z + 1, x + 1, y + 1, z + 1, 4, 0xFFFFFFFFu, isLava ? 1.18f : 0.84f, 0.0f);
            if (!blockSolid(gx, gy, gz - 1)) sw3d_voxel_face(&g, 0, baseTile, x, y, z, x + 1, y + 1, z, 5, 0xFFFFFFFFu, isLava ? 1.18f : 0.84f, 0.0f);
        }
    }
}

/* axis-aligned box in local space, rotated around Y by yawDeg. If portraitSlot >= 0,
 * the +z (front) face uses the portrait atlas; all faces get Minecraft-ish shading. */
static void boxLocal(v3 o, float yawDeg,
                     float mnx, float mny, float mnz, float mxx, float mxy, float mxz,
                     uint32_t tint, int portraitSlot) {
    float al = (float)((tint >> 24) & 0xFF) / 255.0f; if (al <= 0.01f) al = 1.0f;
    uint32_t base = ((uint32_t)(al * 255) << 24) | (tint & 0x00FFFFFFu);
    v3 mn = { mnx, mny, mnz }, mx = { mxx, mxy, mxz };
    /* +z face (front) */
    if (portraitSlot >= 0) {
        sw3d_quad_rot(&g, 1, portraitSlot, o, yawDeg,
            (v3){ mn.x, mn.y, mx.z }, (v3){ mx.x, mn.y, mx.z }, (v3){ mx.x, mx.y, mx.z }, (v3){ mn.x, mx.y, mx.z },
            0xFFFFFFFFu, 1.0f);
    } else {
        sw3d_quad_rot(&g, -1, 0, o, yawDeg,
            (v3){ mn.x, mn.y, mx.z }, (v3){ mx.x, mn.y, mx.z }, (v3){ mx.x, mx.y, mx.z }, (v3){ mn.x, mx.y, mx.z },
            base, 0.95f);
    }
    /* -z face (back) */
    sw3d_quad_rot(&g, -1, 0, o, yawDeg,
        (v3){ mx.x, mn.y, mn.z }, (v3){ mn.x, mn.y, mn.z }, (v3){ mn.x, mx.y, mn.z }, (v3){ mx.x, mx.y, mn.z },
        base, 0.66f);
    /* +x face */
    sw3d_quad_rot(&g, -1, 0, o, yawDeg,
        (v3){ mx.x, mn.y, mx.z }, (v3){ mx.x, mn.y, mn.z }, (v3){ mx.x, mx.y, mn.z }, (v3){ mx.x, mx.y, mx.z },
        base, 0.72f);
    /* -x face */
    sw3d_quad_rot(&g, -1, 0, o, yawDeg,
        (v3){ mn.x, mn.y, mn.z }, (v3){ mn.x, mn.y, mx.z }, (v3){ mn.x, mx.y, mx.z }, (v3){ mn.x, mx.y, mn.z },
        base, 0.82f);
    /* top */
    sw3d_quad_rot(&g, -1, 0, o, yawDeg,
        (v3){ mn.x, mx.y, mx.z }, (v3){ mx.x, mx.y, mx.z }, (v3){ mx.x, mx.y, mn.z }, (v3){ mn.x, mx.y, mn.z },
        base, 1.0f);
    /* bottom */
    sw3d_quad_rot(&g, -1, 0, o, yawDeg,
        (v3){ mn.x, mn.y, mn.z }, (v3){ mx.x, mn.y, mn.z }, (v3){ mx.x, mn.y, mx.z }, (v3){ mn.x, mn.y, mx.z },
        base, 0.45f);
}

static void drawFighter(Fighter *f) {
    float moving = (gMoveX != 0 || gMoveZ != 0 || (f->isAI && (gAIX != 0 || gAIZ != 0))) ? 1.0f : 0.0f;
    float swing = sinf(f->walkPhase) * 0.20f * moving;
    float punchExt = 0.0f;
    if (f->punchAnim > 0.0f) {
        float prog = 1.0f - f->punchAnim / 0.26f;
        punchExt = sinf(prog * 3.14159265f) * 0.5f;
    }
    v3 o = { f->x, f->y, f->z };
    uint32_t body = f->body, dark = f->body, mid = f->body;
    /* darken for limbs */
    dark = ((dark >> 2) & 0x3F3F3Fu) | (f->body & 0xFF000000u);
    mid = ((mid >> 1) & 0x7F7F7Fu) | (f->body & 0xFF000000u);
    if (f->stun > 0.05f) { body = 0xFFF2F2F2u; mid = 0xFFD8D8D8u; dark = 0xFFB0B0B0u; }
    /* legs */
    boxLocal(o, f->yaw, -0.31f, 0.0f, -0.16f + swing, -0.04f, 0.78f, 0.16f + swing, dark, -1);
    boxLocal(o, f->yaw, 0.04f, 0.0f, -0.16f - swing, 0.31f, 0.78f, 0.16f - swing, dark, -1);
    /* body */
    boxLocal(o, f->yaw, -0.33f, 0.74f, -0.18f, 0.33f, 1.46f, 0.18f, mid, -1);
    /* arms (left back swing, right is the punching arm) */
    boxLocal(o, f->yaw, -0.55f, 0.76f, -0.13f - swing, -0.31f, 1.48f, 0.13f - swing, body, -1);
    boxLocal(o, f->yaw, 0.31f, 0.76f, -0.13f + punchExt, 0.55f, 1.48f, 0.13f + punchExt, body, -1);
    /* head with CB4 portrait on the front (+z) face */
    boxLocal(o, f->yaw, -0.27f, 1.42f, -0.27f, 0.27f, 1.94f, 0.27f, body, f->faceSlot);
    /* super-charged aura: ember cubes drift up */
    if (f->super_ >= 100.0f && (xs32() % 100) < 22) {
        spawnParticle(f->x + ((xs32() % 60) - 30) / 100.0f, f->y + 0.3f, f->z + ((xs32() % 60) - 30) / 100.0f,
                      0, 1.6f, 0, 0.5f, 0.06f, 0xFFFFB03Bu);
    }
}

/* ---------------- HUD helpers ---------------- */
static void drawTextShadow(float x, float y, float scale, uint32_t color, const char *text) {
    sw3d_text(&g, x + scale * 0.6f, y + scale * 0.6f, scale, 0xCC000000u, text);
    sw3d_text(&g, x, y, scale, color, text);
}
static void drawTextCentered(float y, float scale, uint32_t color, const char *text) {
    float w = sw3d_text_width(scale, text);
    drawTextShadow((VW - w) * 0.5f, y, scale, color, text);
}

static void drawBar(float x, float y, float w, float h, float frac, uint32_t fill, uint32_t back, int alignRight) {
    frac = clampf(frac, 0.0f, 1.0f);
    sw3d_rect(&g, x - 1, y - 1, w + 2, h + 2, 0xE0101010u);
    sw3d_rect(&g, x, y, w, h, back);
    float fw = w * frac;
    if (fw > 0.5f) {
        if (alignRight) sw3d_rect(&g, x + (w - fw), y, fw, h, fill);
        else sw3d_rect(&g, x, y, fw, h, fill);
    }
}

static uint32_t hpColor(float frac) {
    if (frac > 0.55f) return 0xFF4CDD6Fu;
    if (frac > 0.28f) return 0xFFF2C230u;
    return 0xFFF04A38u;
}

static void drawHUD(void) {
    char buf[64];
    /* player bars */
    drawTextShadow(12, 8, 2, 0xFFFFFFFFu, "YOU");
    sw3d_text(&g, 12 + sw3d_text_width(2, "YOU "), 8, 2, 0xFFF5D76Eu, gPlayer.name);
    drawBar(12, 28, 200, 13, gPlayer.hp / 100.0f, hpColor(gPlayer.hp / 100.0f), 0xFF3A1010u, 0);
    drawBar(12, 44, 200, 6, gPlayer.super_ / 100.0f, 0xFF3FD8FFu, 0xFF0F2C33u, 0);
    if (gPlayer.super_ >= 100.0f) drawTextShadow(12, 56, 1, 0xFF3FD8FFu, "SUPER READY [Q]");
    if (gCombo >= 2) {
        snprintf(buf, sizeof(buf), "COMBO x%d", gCombo);
        drawTextShadow(12, 78, 2, 0xFFFFB03Bu, buf);
    }
    /* opponent bars */
    snprintf(buf, sizeof(buf), "%s CPU", gAI.name);
    float ow = sw3d_text_width(2, buf);
    drawTextShadow(VW - 12 - ow, 8, 2, 0xFFFFFFFFu, buf);
    drawBar(VW - 212, 28, 200, 13, gAI.hp / 100.0f, hpColor(gAI.hp / 100.0f), 0xFF3A1010u, 1);
    drawBar(VW - 212, 44, 200, 6, gAI.super_ / 100.0f, 0xFF3FD8FFu, 0xFF0F2C33u, 1);
    /* timer */
    int tsec = (int)ceilf(gRoundT);
    snprintf(buf, sizeof(buf), "%d:%02d", tsec / 60, tsec % 60);
    float tw = sw3d_text_width(3, buf);
    sw3d_rect(&g, VW / 2 - tw / 2 - 8, 6, tw + 16, 28, 0xA0101010u);
    sw3d_text(&g, VW / 2 - tw / 2, 8, 3, tsec <= 10 ? 0xFFF04A38u : 0xFFFFFFFFu, buf);
    /* round pips */
    for (int i = 0; i < 2; i++) {
        uint32_t pc = (i < gWinsP) ? 0xFF3FD8FFu : 0xFF2A2A2Au;
        uint32_t ac = (i < gWinsA) ? 0xFFF04A38u : 0xFF2A2A2Au;
        sw3d_rect(&g, VW / 2 - 46 + i * 14, 36, 11, 11, pc);
        sw3d_rect(&g, VW / 2 + 35 + i * 14, 36, 11, 11, ac);
    }
    /* crosshair */
    sw3d_rect(&g, VW / 2 - 1, VH / 2 - 7, 2, 5, 0xCCFFFFFFu);
    sw3d_rect(&g, VW / 2 - 1, VH / 2 + 2, 2, 5, 0xCCFFFFFFu);
    sw3d_rect(&g, VW / 2 - 7, VH / 2 - 1, 5, 2, 0xCCFFFFFFu);
    sw3d_rect(&g, VW / 2 + 2, VH / 2 - 1, 5, 2, 0xCCFFFFFFu);
    /* announce */
    if (gAnnounceT > 0) {
        uint32_t col = 0xFFFFFFFFu;
        if (strstr(gAnnounce, "FIGHT")) col = 0xFFF5D76Eu;
        else if (strstr(gAnnounce, "K.O.")) col = 0xFFFF8A2Au;
        else if (strstr(gAnnounce, "VICTORY")) col = 0xFF4CDD6Fu;
        else if (strstr(gAnnounce, "DEFEAT")) col = 0xFFF04A38u;
        else if (strstr(gAnnounce, "TIME")) col = 0xFFF2C230u;
        float scale = 4;
        float w = sw3d_text_width(scale, gAnnounce);
        drawTextShadow((VW - w) * 0.5f, 104, scale, col, gAnnounce);
    }
    /* low-hp vignette */
    if (gPlayer.hp < 30.0f) {
        float pulse = 0.5f + 0.5f * sinf((float)clock() * 0.008f);
        sw3d_rect(&g, 0, 0, VW, 6, (uint32_t)(90 + 60 * pulse) << 24 | 0x00F04A38u);
        sw3d_rect(&g, 0, VH - 6, VW, 6, (uint32_t)(90 + 60 * pulse) << 24 | 0x00F04A38u);
        sw3d_rect(&g, 0, 0, 6, VH, (uint32_t)(90 + 60 * pulse) << 24 | 0x00F04A38u);
        sw3d_rect(&g, VW - 6, 0, 6, VH, (uint32_t)(90 + 60 * pulse) << 24 | 0x00F04A38u);
    }
    /* hit flash */
    if (gHitFlash > 0.02f) {
        uint32_t a = (uint32_t)(clampf(gHitFlash, 0.0f, 0.5f) * 255);
        sw3d_rect(&g, 0, 0, VW, VH, (a << 24) | 0x00FF3020u);
    }
    /* touch controls */
    if (gTouchButtons) {
        const char *labels[4] = { "PUNCH", "DASH", "SUPER", "JUMP" };
        for (int i = 0; i < 4; i++) {
            float bx = VW - 74 - (i % 2) * 78, by = VH - 74 - (i / 2) * 66;
            sw3d_rect(&g, bx, by, 66, 54, 0x68000000u);
            sw3d_rect_border(&g, bx, by, 66, 54, 0xA0FFFFFFu, 2);
            float w = sw3d_text_width(1, labels[i]);
            sw3d_text(&g, bx + (66 - w) * 0.5f, by + 22, 1, 0xFFFFFFFFu, labels[i]);
        }
    }
}

static void drawMatchEnd(void) {
    sw3d_rect(&g, 0, 0, VW, VH, 0x78000000u);
    uint32_t col = (gWinsP >= 2) ? 0xFF4CDD6Fu : 0xFFF04A38u;
    const char *title = (gWinsP >= 2) ? "VICTORY" : "DEFEAT";
    float w = sw3d_text_width(5.0f, title);
    drawTextShadow((VW - w) * 0.5f, 66, 5.0f, col, title);
    char buf[40];
    snprintf(buf, sizeof(buf), "ROUNDS   %d : %d", gWinsP, gWinsA);
    drawTextCentered(168, 2, 0xFFFFFFFFu, buf);
    const char *sub = (gWinsP >= 2) ? "THE ARENA IS YOURS, CHAMPION." : "THE CUBES WILL HAVE THEIR REVENGE.";
    drawTextCentered(204, 1, 0xFFC8C8C8u, sub);
    /* buttons */
    int bx1 = (VW - 170) / 2 - 90, bx2 = (VW - 170) / 2 + 100;
    sw3d_rect(&g, bx1, 300, 170, 30, 0xFFE8B93Cu);
    float w1 = sw3d_text_width(2, "REMATCH");
    sw3d_text(&g, bx1 + (170 - w1) * 0.5f, 307, 2, 0xFF201000u, "REMATCH");
    sw3d_rect(&g, bx2, 300, 170, 30, 0xFF30363Cu);
    sw3d_rect_border(&g, bx2, 300, 170, 30, 0xFF80888Fu, 2);
    float w2 = sw3d_text_width(2, "MENU");
    sw3d_text(&g, bx2 + (170 - w2) * 0.5f, 307, 2, 0xFFFFFFFFu, "MENU");
}

/* ---------------- menu ---------------- */
static void drawMenu(void) {
    drawWorld();
    /* preview dummies showing the pick */
    v3 d1 = { -1.7f, gHeight[20][22] + 1.0f, 0.0f };
    v3 d2 = { 1.7f, gHeight[24][22] + 1.0f, 0.0f };
    Fighter p1; memset(&p1, 0, sizeof(p1));
    float t = gMenuOrbit;
    v3 cam = { sinf(t) * 16.5f, 10.2f, cosf(t) * 16.5f };
    float faceCam1 = atan2f(cam.x - d1.x, cam.z - d1.z) * 57.29577951f;
    float faceCam2 = atan2f(cam.x - d2.x, cam.z - d2.z) * 57.29577951f;
    p1.faceSlot = DEFS[gSelected].slot; p1.body = DEFS[gSelected].body; p1.x = d1.x; p1.y = d1.y; p1.z = d1.z;
    p1.yaw = faceCam1; p1.super_ = 100.0f;
    Fighter p2; memset(&p2, 0, sizeof(p2));
    p2.faceSlot = DEFS[(gSelected + 1) % 6].slot; p2.body = DEFS[(gSelected + 1) % 6].body; p2.x = d2.x; p2.y = d2.y; p2.z = d2.z;
    p2.yaw = faceCam2; p2.super_ = 0.0f;
    gMoveX = 0; gMoveZ = 0; gAIX = 0; gAIZ = 0;
    drawFighter(&p1);
    drawFighter(&p2);
    /* dim + UI */
    sw3d_rect(&g, 0, 0, VW, VH, 0x50000000u);
    drawTextCentered(16, 4, 0xFFF5D76Eu, "CUBIC BATTLE 4");
    drawTextCentered(52, 2, 0xFFFFFFFFu, "VOXEL ARENA");
    drawTextCentered(76, 1, 0xFFA8ADB5u, "THE ORIGINAL, NOW IN 3D");
    drawTextCentered(100, 2, 0xFFFFFFFFu, "CHOOSE YOUR FIGHTER");
    /* portraits */
    int x0 = (VW - 6 * 96) / 2;
    for (int i = 0; i < 6; i++) {
        int px = x0 + i * 96;
        int selected = (i == gSelected);
        sw3d_rect(&g, px + 4, 118, 88, 118, selected ? 0x90303A2Cu : 0x70000000u);
        if (selected) sw3d_rect_border(&g, px + 4, 118, 88, 118, 0xFFF5D76Eu, 3);
        sw3d_tex_rect(&g, 1, i, px + 15, 126, 66, 66, 0xFFFFFFFFu);
        float nw = sw3d_text_width(1, DEFS[i].name);
        sw3d_text(&g, px + 4 + (88 - nw) * 0.5f, 206, 1, selected ? 0xFFF5D76Eu : 0xFFE8ECEFu, DEFS[i].name);
    }
    /* vs line */
    char buf[48];
    snprintf(buf, sizeof(buf), "VS CPU: %s", DEFS[(gSelected + 1) % 6].name);
    drawTextCentered(246, 1, 0xFFB8BEC6u, buf);
    /* TO BATTLE button */
    int bx = (VW - 220) / 2;
    sw3d_rect(&g, bx, 300, 220, 34, 0xFFE8B93Cu);
    sw3d_rect_border(&g, bx, 300, 220, 34, 0xFF7A5A10u, 2);
    float tw = sw3d_text_width(2, "TO BATTLE!");
    sw3d_text(&g, bx + (220 - tw) * 0.5f, 309, 2, 0xFF201000u, "TO BATTLE!");
    drawTextCentered(344, 1, 0xFF8A9098u, "WASD MOVE  |  LMB PUNCH  |  E DASH  |  Q SUPER");
}

static void drawBattle(void) {
    /* camera behind player */
    float yr = gCamYaw * 0.0174533f, pr = gCamPitch * 0.0174533f;
    float dist = 4.35f;
    v3 pivot = { gPlayer.x, gPlayer.y + 1.25f, gPlayer.z };
    float cp = cosf(pr);
    v3 offset = { -sinf(yr) * cp * dist, -sinf(pr) * dist + 0.6f, -cosf(yr) * cp * dist };
    v3 cam = { pivot.x + offset.x, pivot.y + offset.y, pivot.z + offset.z };
    /* keep the camera out of solid blocks: sphere-cast from the pivot outward */
    {
        v3 off = { cam.x - pivot.x, cam.y - pivot.y, cam.z - pivot.z };
        float len = sqrtf(off.x * off.x + off.y * off.y + off.z * off.z);
        if (len > 0.001f) {
            v3 dir = { off.x / len, off.y / len, off.z / len };
            float freeDist = 0.0f;
            for (float d = 0.2f; d <= len; d += 0.15f) {
                v3 p = { pivot.x + dir.x * d, pivot.y + dir.y * d, pivot.z + dir.z * d };
                int gx = (int)floorf(p.x + WORLD / 2.0f), gy = (int)floorf(p.y), gz = (int)floorf(p.z + WORLD / 2.0f);
                if (blockSolid(gx, gy, gz)) break;
                freeDist = d;
            }
            cam.x = pivot.x + dir.x * freeDist;
            cam.y = pivot.y + dir.y * freeDist;
            cam.z = pivot.z + dir.z * freeDist;
        }
    }
    /* shake */
    if (gShake > 0.0f) {
        float s = gShake * 0.35f;
        cam.x += (((int)(xs32() % 2000) - 1000) / 1000.0f) * s;
        cam.y += (((int)(xs32() % 2000) - 1000) / 1000.0f) * s;
        cam.z += (((int)(xs32() % 2000) - 1000) / 1000.0f) * s;
    }
    gCamPos = cam;
    sw3d_set_camera(&g, cam, gCamYaw, gCamPitch, 66.0f);
    sw3d_begin_frame(&g, 0.16f, 0.46f, 0.78f, 0);
    drawWorld();
    drawFighter(&gPlayer);
    drawFighter(&gAI);
    /* particles: chunky voxel sparks */
    for (int i = 0; i < MAX_PARTICLES; i++) {
        Particle *p = &gParticles[i];
        if (p->life <= 0) continue;
        float sx, sy;
        v3 wp = { p->x, p->y, p->z };
        if (!sw3d_project(&g, wp, &sx, &sy)) continue;
        float zdist = 1.0f;
        /* crude perspective size: reuse projected delta of a small offset */
        v3 wp2 = { p->x + p->size, p->y, p->z };
        float sx2, sy2;
        if (sw3d_project(&g, wp2, &sx2, &sy2)) zdist = fabsf(sx2 - sx) / p->size * 60.0f + 1.0f;
        float sz = clampf(p->size * 260.0f / zdist, 2.0f, 14.0f);
        uint32_t a = (uint32_t)(clampf(p->life / 0.7f, 0.0f, 1.0f) * 255);
        sw3d_rect(&g, sx - sz * 0.5f, sy - sz * 0.5f, sz, sz, (a << 24) | (p->color & 0x00FFFFFFu));
    }
    /* popups */
    for (int i = 0; i < MAX_POPUPS; i++) {
        Popup *p = &gPopups[i];
        if (p->age >= 1.6f) continue;
        float sx, sy;
        v3 wp = { p->x, p->y + p->age * 0.9f, p->z };
        if (!sw3d_project(&g, wp, &sx, &sy)) continue;
        uint32_t a = (uint32_t)(clampf((1.6f - p->age) / 1.6f, 0.0f, 1.0f) * 255);
        float w = sw3d_text_width(2, p->text);
        sw3d_text(&g, sx - w * 0.5f, sy, 2, (a << 24) | (p->color & 0x00FFFFFFu), p->text);
    }
    drawHUD();
    if (gPhase == PHASE_MATCH_END) drawMatchEnd();
}

/* ---------------- public API ---------------- */
static void drawFrame(void) {
    drawBattle();
}

int voxel_init(const char *assetsDir) {
    size_t n = strlen(assetsDir);
    snprintf(gAssets, sizeof(gAssets), "%s%s", assetsDir, (n > 0 && assetsDir[n - 1] == '/') ? "" : "/");
    if (!sw3d_init(&g, VW, VH)) return 0;
    sw3d_gen_block_atlas(&g);
    for (int i = 0; i < 6; i++) {
        char path[640];
        snprintf(path, sizeof(path), "%stextures/%s", gAssets, DEFS[i].portrait);
        sw3d_load_portrait(&g, i, path);
    }
    xsState ^= (uint32_t)time(NULL);
    worldGen(12345u);
    voxel_resize(VW, VH);
    gPhase = PHASE_MENU;
    gMenuOrbit = 0.6f;
    return 1;
}

void voxel_shutdown(void) {
    sw3d_shutdown(&g);
}

void voxel_resize(int w, int h) { (void)w; (void)h; }

void voxel_frame(float dt) {
    if (dt > 0.05f) dt = 0.05f;
    updateGame(dt);
    gTimeMs += (uint32_t)(dt * 1000.0f);
    if (gPhase == PHASE_MENU) {
        float t = gMenuOrbit;
        v3 cam = { sinf(t) * 16.5f, 10.2f, cosf(t) * 16.5f };
        float yawToCenter = atan2f(-cam.x, -cam.z) * 57.29577951f;
        gCamPos = cam;
        sw3d_set_camera(&g, cam, yawToCenter, -27.0f, 68.0f);
        sw3d_begin_frame(&g, 0.0f, 0.0f, 0.0f, (float)gTimeMs * 0.001f);
        drawMenu();
        return;
    }
    drawFrame();
}

void voxel_key(int vkey, int down) {
    keyWASD[vkey] = down ? 1 : 0;
    if (!down) return;
    if (gPhase == PHASE_MENU) {
        if (vkey == VKEY_LEFT) { gSelected = (gSelected + 5) % 6; gAudioEvent = 6; }
        else if (vkey == VKEY_RIGHT) { gSelected = (gSelected + 1) % 6; gAudioEvent = 6; }
        else if (vkey == VKEY_CONFIRM) { gAudioEvent = 6; startMatch(); }
        else if (vkey == VKEY_ESCAPE) { gQuitRequested = 1; }
        return;
    }
    if (vkey == VKEY_ESCAPE) { gPhase = PHASE_MENU; gMenuOrbit = 0.6f; return; }
    if (gPhase != PHASE_FIGHT) return;
    if (vkey == VKEY_JUMP) keyJump = 1;
    else if (vkey == VKEY_DASH) keyDash = 1;
    else if (vkey == VKEY_SUPER) keySuper = 1;
    else if (vkey == VKEY_ATTACK) mouseL = 1;
}

void voxel_mouse_move(float dx, float dy) {
    mouseDX += dx;
    mouseDY += dy;
}

void voxel_mouse_pos(float x, float y) {
    mouseAbsX = x;
    mouseAbsY = y;
}

void voxel_mouse_button(int button, int down) {
    if (button != 0 || !down) return;
    if (gPhase == PHASE_FIGHT) { mouseL = 1; return; }
    if (mouseAbsX >= 0) { mouseClickX = (int)mouseAbsX; mouseClickY = (int)mouseAbsY; }
}

void voxel_set_touch_buttons(int enabled) { gTouchButtons = enabled ? 1 : 0; }
int voxel_touch_buttons_enabled(void) { return gTouchButtons; }

void voxel_touch(int id, float x, float y, int phase) {
    if (phase == 0) { /* down */
        if (gTouchButtons) {
            for (int i = 0; i < 4; i++) {
                float bx = VW - 74 - (i % 2) * 78, by = VH - 74 - (i / 2) * 66;
                if (x >= bx && x < bx + 66 && y >= by && y < by + 54) {
                    if (i == 0) mouseL = 1;
                    else if (i == 1) keyDash = 1;
                    else if (i == 2) keySuper = 1;
                    else keyJump = 1;
                    return;
                }
            }
        }
        if (x < VW * 0.45f && gJoyId < 0) {
            gJoyId = id; gJoyAnchorX = x; gJoyAnchorY = y; gJoyX = 0; gJoyY = 0;
            return;
        }
        if (gLookId < 0) { gLookId = id; gLookLastX = x; gLookLastY = y; }
        return;
    }
    if (phase == 1) { /* move */
        if (id == gJoyId) {
            float dx = x - gJoyAnchorX, dy = y - gJoyAnchorY;
            float len = sqrtf(dx * dx + dy * dy);
            float maxR = 44.0f;
            if (len > maxR) { dx = dx / len * maxR; dy = dy / len * maxR; }
            gJoyX = dx / maxR; gJoyY = -dy / maxR;
            return;
        }
        if (id == gLookId) {
            voxel_mouse_move((x - gLookLastX) * 1.6f, (y - gLookLastY) * 1.6f);
            gLookLastX = x; gLookLastY = y;
        }
        return;
    }
    /* up */
    if (id == gJoyId) { gJoyId = -1; gJoyX = 0; gJoyY = 0; }
    if (id == gLookId) gLookId = -1;
}

int voxel_audio_event(void) {
    int e = (int)gAudioEvent;
    gAudioEvent = 0;
    return e;
}

const uint32_t *voxel_framebuffer(int *w, int *h) {
    if (w) *w = VW;
    if (h) *h = VH;
    return g.color;
}

int voxel_input_mode(void) { return (gPhase == PHASE_MENU || gPhase == PHASE_MATCH_END) ? 0 : 1; }
int voxel_quit_requested(void) { return gQuitRequested; }
