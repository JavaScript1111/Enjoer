/* sw3d.c - software Z-buffer 3D renderer (see sw3d.h).
 *
 * Camera space: +z forward, +x right, +y up. Perspective divide is
 * screen-centered. Depth is 1/z (far = smaller); we store z (larger = nearer)
 * and compare directly.
 */
#include "sw3d.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

uint32_t atlasBlocks[ATLAS * ATLAS];
uint32_t atlasFaces[FACES_ATLAS * FACES_ATLAS];

typedef struct { v3 p; float u, v; uint32_t rgba; float fog; } Vtx;
typedef struct { float x, y, invw, u, v, fog; uint32_t rgba; } Vtx2;

static v3 camPos, camRight, camUp, camFwd;
static float camYaw, camPitch, camTanFov, camNear = 0.08f;

static float clampf(float v, float a, float b) { return v < a ? a : (v > b ? b : v); }
static float v3dot(v3 a, v3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static void v3cross(v3 a, v3 b, v3 *o) { o->x = a.y * b.z - a.z * b.y; o->y = a.z * b.x - a.x * b.z; o->z = a.x * b.y - a.y * b.x; }
static float v3len(v3 a) { return sqrtf(v3dot(a, a)); }
static v3 v3norm(v3 a) { float l = v3len(a); v3 o = { l > 1e-9f ? a.x / l : 0, l > 1e-9f ? a.y / l : 0, l > 1e-9f ? a.z / l : 0 }; return o; }

static void basis(void) {
    float yr = camYaw * 0.017453292519943295f;
    float pr = camPitch * 0.017453292519943295f;
    float cp = cosf(pr);
    camFwd.x = sinf(yr) * cp; camFwd.y = sinf(pr); camFwd.z = cosf(yr) * cp;
    v3 wup = { 0, 1, 0 };
    v3cross(camFwd, wup, &camRight);
    float rl = v3len(camRight);
    if (rl < 1e-6f) { camRight.x = 1; camRight.y = 0; camRight.z = 0; }
    else { camRight.x /= rl; camRight.y /= rl; camRight.z /= rl; }
    v3cross(camRight, camFwd, &camUp);
}

static void worldToCam(v3 p, v3 *out) {
    v3 d;
    d.x = p.x - camPos.x; d.y = p.y - camPos.y; d.z = p.z - camPos.z;
    out->x = v3dot(d, camRight);
    out->y = v3dot(d, camUp);
    out->z = v3dot(d, camFwd);
}

static float fogFor(float dist) {
    float fogStart = 45.0f, fogEnd = 105.0f;
    if (dist <= fogStart) return 0.0f;
    return clampf((dist - fogStart) / (fogEnd - fogStart), 0.0f, 0.9f);
}

/* ---------------- frame management ---------------- */
int sw3d_init(Sw3d *s, int w, int h) {
    s->w = w; s->h = h;
    s->color = (uint32_t *)calloc((size_t)w * (size_t)h, 4);
    s->depth = (float *)malloc((size_t)w * (size_t)h * sizeof(float));
    if (!s->color || !s->depth) return 0;
    memset(atlasBlocks, 0, sizeof(atlasBlocks));
    memset(atlasFaces, 0xFF, sizeof(atlasFaces));
    return 1;
}
void sw3d_shutdown(Sw3d *s) { free(s->color); free(s->depth); s->color = NULL; s->depth = NULL; }

void sw3d_set_camera(Sw3d *s, v3 pos, float yawDeg, float pitchDeg, float fovDeg) {
    (void)s;
    camPos = pos; camYaw = yawDeg; camPitch = pitchDeg;
    camTanFov = tanf(fovDeg * 0.5f * 0.017453292519943295f);
    basis();
}

void sw3d_begin_frame(Sw3d *s, float skyR, float skyG, float skyB, float timeSec) {
    (void)timeSec;
    /* vertical sky gradient: zenith (deeper blue) -> horizon (light warm) */
    float horizR = 0.66f, horizG = 0.85f, horizB = 0.98f;
    float topR = 0.16f, topG = 0.42f, topB = 0.78f;
    float botR = 0.28f, botG = 0.36f, botB = 0.30f;
    for (int y = 0; y < s->h; y++) {
        float ndcY = 1.0f - 2.0f * ((float)y + 0.5f) / (float)s->h;
        float horizonOff = -camPitch * 0.017453292519943295f * (1.0f / camTanFov) * 0.9f;
        float rr, gg, bb;
        if (ndcY >= horizonOff) {
            float k = clampf((ndcY - horizonOff) / (1.05f - horizonOff), 0.0f, 1.0f);
            rr = horizR + (topR - horizR) * k;
            gg = horizG + (topG - horizG) * k;
            bb = horizB + (topB - horizB) * k;
        } else {
            float k = clampf((horizonOff - ndcY) / (1.05f + horizonOff), 0.0f, 1.0f);
            rr = horizR + (botR - horizR) * k;
            gg = horizG + (botG - horizG) * k;
            bb = horizB + (botB - horizB) * k;
        }
        uint32_t px = 0xFF000000u | ((uint32_t)(clampf(rr, 0, 1) * 255) << 16)
                    | ((uint32_t)(clampf(gg, 0, 1) * 255) << 8) | (uint32_t)(clampf(bb, 0, 1) * 255);
        uint32_t *row = s->color + (size_t)y * s->w;
        for (int x = 0; x < s->w; x++) row[x] = px;
    }
    /* sun: project point far along sun direction */
    v3 sunDir = v3norm((v3){ 0.45f, 0.68f, 0.55f });
    v3 sunPos = { camPos.x + sunDir.x * 800, camPos.y + sunDir.y * 800, camPos.z + sunDir.z * 800 };
    v3 sc; worldToCam(sunPos, &sc);
    if (sc.z > 1.0f) {
        float f = 1.0f / camTanFov;
        float px = (sc.x * f / sc.z * 0.5f + 0.5f) * s->w;
        float py = (0.5f - sc.y * f / sc.z * 0.5f) * s->h;
        for (int r = 52; r >= 14; r -= 12) {
            float alpha = (float)(52 - r) / 38.0f * 0.30f + 0.05f;
            uint32_t a = (uint32_t)(alpha * 255);
            sw3d_rect(s, px - (float)r, py - (float)r, (float)(2 * r), (float)(2 * r), (a << 24) | 0xFFF6D8u);
        }
        sw3d_rect(s, px - 11, py - 11, 22, 22, 0xFFFFFBE0u);
    }
    (void)skyR; (void)skyG; (void)skyB;
    for (size_t i = 0; i < (size_t)s->w * s->h; i++) s->depth[i] = 1e18f;
}

void sw3d_end_frame(Sw3d *s) { (void)s; }

/* ---------------- rasterizer ---------------- */
static int clipNear(const Vtx *in, int n, Vtx *out) {
    int m = 0;
    for (int i = 0; i < n; i++) {
        Vtx cur = in[i], prev = in[(i + n - 1) % n];
        float dzc = cur.p.z - camNear, dzp = prev.p.z - camNear;
        int cin = dzc >= 0, pin = dzp >= 0;
        if (cin) {
            if (!pin) {
                float t = (camNear - prev.p.z) / (cur.p.z - prev.p.z);
                Vtx w;
                w.p.x = prev.p.x + (cur.p.x - prev.p.x) * t;
                w.p.y = prev.p.y + (cur.p.y - prev.p.y) * t;
                w.p.z = camNear;
                w.u = prev.u + (cur.u - prev.u) * t; w.v = prev.v + (cur.v - prev.v) * t;
                w.rgba = prev.rgba; w.fog = prev.fog + (cur.fog - prev.fog) * t;
                out[m++] = w;
            }
            out[m++] = cur;
        } else if (pin) {
            float t = (camNear - prev.p.z) / (cur.p.z - prev.p.z);
            Vtx w;
            w.p.x = prev.p.x + (cur.p.x - prev.p.x) * t;
            w.p.y = prev.p.y + (cur.p.y - prev.p.y) * t;
            w.p.z = camNear;
            w.u = prev.u + (cur.u - prev.u) * t; w.v = prev.v + (cur.v - prev.v) * t;
            w.rgba = cur.rgba; w.fog = prev.fog + (cur.fog - prev.fog) * t;
            out[m++] = w;
        }
    }
    return m;
}

static void rasterize(Sw3d *s, Vtx2 a, Vtx2 b, Vtx2 c, int atlas, int untextured) {
    float area = (b.x - a.x) * (c.y - a.y) - (c.x - a.x) * (b.y - a.y);
    if (area >= 0.0f) return; /* keep only CCW (after screen flip, draw both ways) */
    float absArea = -area;
    int minx = (int)floorf(fminf(a.x, fminf(b.x, c.x)));
    int maxx = (int)ceilf(fmaxf(a.x, fmaxf(b.x, c.x)));
    int miny = (int)floorf(fminf(a.y, fminf(b.y, c.y)));
    int maxy = (int)ceilf(fmaxf(a.y, fmaxf(b.y, c.y)));
    if (minx < 0) minx = 0; if (miny < 0) miny = 0;
    if (maxx >= s->w) maxx = s->w - 1; if (maxy >= s->h) maxy = s->h - 1;
    const uint32_t *tex = atlas == 0 ? atlasBlocks : atlasFaces;
    int tw = atlas == 0 ? ATLAS : FACES_ATLAS;
    float e0x = b.y - a.y, e0y = a.x - b.x;
    float e1x = c.y - b.y, e1y = b.x - c.x;
    float e2x = a.y - c.y, e2y = c.x - a.x;
    for (int y = miny; y <= maxy; y++) {
        float py = (float)y + 0.5f - a.y;
        for (int x = minx; x <= maxx; x++) {
            float px = (float)x + 0.5f - a.x;
            float w0 = e0x * (py - (b.y - a.y) + (b.y - a.y)) - e0y * 0.0f; /* placeholder, recomputed below */
            (void)w0;
            /* edge functions directly */
            float l0 = (b.x - c.x) * ((float)y + 0.5f - c.y) - (b.y - c.y) * ((float)x + 0.5f - c.x);
            float l1 = (c.x - a.x) * ((float)y + 0.5f - a.y) - (c.y - a.y) * ((float)x + 0.5f - a.x);
            float l2 = (a.x - b.x) * ((float)y + 0.5f - b.y) - (a.y - b.y) * ((float)x + 0.5f - b.x);
            float tot = l0 + l1 + l2;
            if (fabsf(tot) < 1e-9f) continue;
            float b0 = l0 / tot, b1 = l1 / tot, b2 = l2 / tot;
            if (b0 < 0 || b1 < 0 || b2 < 0) continue;
            float iz = a.invw * b0 + b.invw * b1 + c.invw * b2;
            if (iz <= 0) continue;
            float z = 1.0f / iz;
            uint32_t argb = 0;
            if (untextured) {
                uint32_t rr = (uint32_t)((((a.rgba >> 16) & 0xFF) * b0 + ((b.rgba >> 16) & 0xFF) * b1 + ((c.rgba >> 16) & 0xFF) * b2) + 0.5f);
                uint32_t gg = (uint32_t)((((a.rgba >> 8) & 0xFF) * b0 + ((b.rgba >> 8) & 0xFF) * b1 + ((c.rgba >> 8) & 0xFF) * b2) + 0.5f);
                uint32_t bb = (uint32_t)(((a.rgba & 0xFF) * b0 + (b.rgba & 0xFF) * b1 + (c.rgba & 0xFF) * b2) + 0.5f);
                argb = 0xFF000000u | (rr << 16) | (gg << 8) | bb;
            } else {
                float pu = a.u * a.invw * b0 + b.u * b.invw * b1 + c.u * c.invw * b2;
                float pv = a.v * a.invw * b0 + b.v * b.invw * b1 + c.v * c.invw * b2;
                float u = pu * z, v = pv * z;
                int tx = (int)(u * tw), ty = (int)(v * tw);
                if (tx < 0) tx = 0; if (ty < 0) ty = 0; if (tx >= tw) tx = tw - 1; if (ty >= tw) ty = tw - 1;
                uint32_t texel = tex[(size_t)ty * tw + tx];
                if ((texel >> 24) < 128) continue;
                uint32_t vr = (uint32_t)((((a.rgba >> 16) & 0xFF) * b0 + ((b.rgba >> 16) & 0xFF) * b1 + ((c.rgba >> 16) & 0xFF) * b2) + 0.5f);
                uint32_t vg = (uint32_t)((((a.rgba >> 8) & 0xFF) * b0 + ((b.rgba >> 8) & 0xFF) * b1 + ((c.rgba >> 8) & 0xFF) * b2) + 0.5f);
                uint32_t vb = (uint32_t)(((a.rgba & 0xFF) * b0 + (b.rgba & 0xFF) * b1 + (c.rgba & 0xFF) * b2) + 0.5f);
                uint32_t tr = (uint32_t)((((texel >> 16) & 0xFF) * vr + 127) / 255);
                uint32_t tg = (uint32_t)((((texel >> 8) & 0xFF) * vg + 127) / 255);
                uint32_t tb = (uint32_t)(((texel & 0xFF) * vb + 127) / 255);
                argb = 0xFF000000u | (tr << 16) | (tg << 8) | tb;
            }
            float fog = a.fog * b0 + b.fog * b1 + c.fog * b2;
            if (fog > 0.001f) {
                fog = clampf(fog, 0.0f, 0.9f);
                uint32_t fr = (uint32_t)(((argb >> 16) & 0xFF) * (1 - fog) + 168 * fog + 0.5f);
                uint32_t fg = (uint32_t)(((argb >> 8) & 0xFF) * (1 - fog) + 196 * fog + 0.5f);
                uint32_t fb = (uint32_t)((argb & 0xFF) * (1 - fog) + 224 * fog + 0.5f);
                argb = 0xFF000000u | (fr << 16) | (fg << 8) | fb;
            }
            size_t di = (size_t)y * s->w + (size_t)x;
            if (z <= s->depth[di]) { /* z is distance; nearer has smaller z! */
                /* we store raw z (camera distance) - nearer is smaller */
                if (z < s->depth[di]) { s->depth[di] = z; s->color[di] = argb; }
            }
        }
    }
}

static void drawTris(Sw3d *s, const Vtx *in, int n, int atlas, int untextured) {
    Vtx clipped[10];
    int m = clipNear(in, n, clipped);
    if (m < 3) return;
    float f = 1.0f / camTanFov;
    for (int t = 1; t + 1 < m; t++) {
        Vtx tri[3] = { clipped[0], clipped[t], clipped[t + 1] };
        Vtx2 p2[3];
        for (int i = 0; i < 3; i++) {
            float iz = 1.0f / tri[i].p.z;
            p2[i].x = (tri[i].p.x * f * iz * 0.5f + 0.5f) * s->w;
            p2[i].y = (0.5f - tri[i].p.y * f * iz * 0.5f) * s->h;
            p2[i].invw = iz;
            p2[i].u = tri[i].u; p2[i].v = tri[i].v;
            p2[i].rgba = tri[i].rgba; p2[i].fog = tri[i].fog;
        }
        /* emit both windings (faces may be wound either way) */
        rasterize(s, p2[0], p2[1], p2[2], atlas, untextured);
        rasterize(s, p2[2], p2[1], p2[0], atlas, untextured);
    }
}

/* ---------------- public API ---------------- */
static void emitFaceQuad(Sw3d *s, int atlas, int untextured,
                         v3 p0, v3 p1, v3 p2, v3 p3,
                         float u0, float v0, float u1, float v1,
                         uint32_t shadeRGBA, float fog) {
    (void)fog;
    Vtx in[4];
    worldToCam(p0, &in[0].p); worldToCam(p1, &in[1].p); worldToCam(p2, &in[2].p); worldToCam(p3, &in[3].p);
    in[0].u = u0; in[0].v = v1; in[1].u = u1; in[1].v = v1; in[2].u = u1; in[2].v = v0; in[3].u = u0; in[3].v = v0;
    float cx = (in[0].p.x + in[1].p.x + in[2].p.x + in[3].p.x) * 0.25f;
    float cy = (in[0].p.y + in[1].p.y + in[2].p.y + in[3].p.y) * 0.25f;
    float cz = (in[0].p.z + in[1].p.z + in[2].p.z + in[3].p.z) * 0.25f;
    float dist = sqrtf(cx * cx + cy * cy + cz * cz);
    float fg = fogFor(dist);
    for (int i = 0; i < 4; i++) { in[i].rgba = shadeRGBA; in[i].fog = fg; }
    drawTris(s, in, 4, atlas, untextured);
}

void sw3d_voxel_face(Sw3d *s, int atlas, int tile,
                     float x0, float y0, float z0, float x1, float y1, float z1,
                     int face, uint32_t tint, float shade, float fogIgnored) {
    (void)fogIgnored;
    int tilePx = atlas == 0 ? BLOCK_TILE : FACE_TILE;
    int grid = atlas == 0 ? ATLAS / BLOCK_TILE : FACES_ATLAS / FACE_TILE;
    int tc = tile % grid, tr = tile / grid;
    float u0 = (float)(tc * tilePx) / (float)(atlas == 0 ? ATLAS : FACES_ATLAS);
    float v0 = (float)(tr * tilePx) / (float)(atlas == 0 ? ATLAS : FACES_ATLAS);
    float u1 = (float)((tc + 1) * tilePx) / (float)(atlas == 0 ? ATLAS : FACES_ATLAS);
    float v1 = (float)((tr + 1) * tilePx) / (float)(atlas == 0 ? ATLAS : FACES_ATLAS);
    /* bake shade into tint for this face */
    float a = (float)((tint >> 24) & 0xFF) / 255.0f; if (a <= 0.01f) a = 1.0f;
    uint32_t rgba = ((uint32_t)(a * 255) << 24)
        | ((uint32_t)(clampf(((tint >> 16) & 0xFF) * shade, 0, 255)) << 16)
        | ((uint32_t)(clampf(((tint >> 8) & 0xFF) * shade, 0, 255)) << 8)
        | (uint32_t)(clampf((tint & 0xFF) * shade, 0, 255));
    v3 q[4];
    switch (face) {
        case 0: /* +X */ q[0]=(v3){x1,y0,z1}; q[1]=(v3){x1,y0,z0}; q[2]=(v3){x1,y1,z0}; q[3]=(v3){x1,y1,z1}; break;
        case 1: /* -X */ q[0]=(v3){x0,y0,z0}; q[1]=(v3){x0,y0,z1}; q[2]=(v3){x0,y1,z1}; q[3]=(v3){x0,y1,z0}; break;
        case 2: /* +Y (top) */ q[0]=(v3){x0,y1,z1}; q[1]=(v3){x1,y1,z1}; q[2]=(v3){x1,y1,z0}; q[3]=(v3){x0,y1,z0}; break;
        case 3: /* -Y (bottom) */ q[0]=(v3){x0,y0,z0}; q[1]=(v3){x1,y0,z0}; q[2]=(v3){x1,y0,z1}; q[3]=(v3){x0,y0,z1}; break;
        default:/* +Z */ q[0]=(v3){x1,y0,z1}; q[1]=(v3){x0,y0,z1}; q[2]=(v3){x0,y1,z1}; q[3]=(v3){x1,y1,z1}; break;
        case 5: /* -Z */ q[0]=(v3){x0,y0,z0}; q[1]=(v3){x1,y0,z0}; q[2]=(v3){x1,y1,z0}; q[3]=(v3){x0,y1,z0}; break;
    }
    emitFaceQuad(s, atlas, 0, q[0], q[1], q[2], q[3], u0, v0, u1, v1, rgba, 0.0f);
}

void sw3d_tri_flat(Sw3d *s, v3 a, v3 b, v3 c, uint32_t argb, float fog) {
    (void)fog;
    Vtx in[3];
    worldToCam(a, &in[0].p); worldToCam(b, &in[1].p); worldToCam(c, &in[2].p);
    float dist = v3len((v3){ (a.x + b.x + c.x) / 3 - camPos.x, (a.y + b.y + c.y) / 3 - camPos.y, (a.z + b.z + c.z) / 3 - camPos.z });
    float fg = fogFor(dist);
    for (int i = 0; i < 3; i++) { in[i].u = 0; in[i].v = 0; in[i].rgba = argb; in[i].fog = fg; }
    drawTris(s, in, 3, 0, 1);
}


/* Rotated (yaw) textured/untextured quad. atlas: 0 blocks, 1 faces, -1 flat tint.
 * tile: tile index (only when atlas >= 0). Corners are in LOCAL space, origin
 * is the entity anchor, yawDeg rotates around Y. */
void sw3d_quad_rot(Sw3d *s, int atlas, int tile, v3 origin, float yawDeg,
                   v3 a, v3 b, v3 c, v3 d, uint32_t tint, float shade) {
    float u0 = 0, v0 = 0, u1 = 0, v1 = 0;
    if (atlas >= 0) {
        int tilePx = atlas == 0 ? BLOCK_TILE : FACE_TILE;
        int grid = atlas == 0 ? ATLAS / BLOCK_TILE : FACES_ATLAS / FACE_TILE;
        int tc = tile % grid, tr = tile / grid;
        int atlasPx = atlas == 0 ? ATLAS : FACES_ATLAS;
        u0 = (float)(tc * tilePx) / atlasPx;
        v0 = (float)(tr * tilePx) / atlasPx;
        u1 = (float)((tc + 1) * tilePx) / atlasPx;
        v1 = (float)((tr + 1) * tilePx) / atlasPx;
    }
    float al = (float)((tint >> 24) & 0xFF) / 255.0f; if (al <= 0.01f) al = 1.0f;
    uint32_t rgba = ((uint32_t)(al * 255) << 24)
        | ((uint32_t)(clampf(((tint >> 16) & 0xFF) * shade, 0, 255)) << 16)
        | ((uint32_t)(clampf(((tint >> 8) & 0xFF) * shade, 0, 255)) << 8)
        | (uint32_t)(clampf((tint & 0xFF) * shade, 0, 255));
    float yr = yawDeg * 0.017453292519943295f;
    float cs = cosf(yr), sn = sinf(yr);
    v3 w[4];
    const v3 L[4] = { a, b, c, d };
    for (int i = 0; i < 4; i++) {
        w[i].x = origin.x + L[i].x * cs + L[i].z * sn;
        w[i].y = origin.y + L[i].y;
        w[i].z = origin.z - L[i].x * sn + L[i].z * cs;
    }
    if (atlas < 0) {
        emitFaceQuad(s, 0, 1, w[0], w[1], w[2], w[3], 0, 0, 0, 0, rgba, 0.0f);
    } else {
        emitFaceQuad(s, atlas, 0, w[0], w[1], w[2], w[3], u0, v0, u1, v1, rgba, 0.0f);
    }
}

/* ---------------- HUD ---------------- */
void sw3d_rect(Sw3d *s, float x, float y, float w, float h, uint32_t argb) {
    int x0 = (int)floorf(x), y0 = (int)floorf(y);
    int x1 = (int)ceilf(x + w), y1 = (int)ceilf(y + h);
    if (x0 < 0) x0 = 0; if (y0 < 0) y0 = 0;
    if (x1 > s->w) x1 = s->w; if (y1 > s->h) y1 = s->h;
    uint32_t a = (argb >> 24) & 0xFF;
    if (a == 255) {
        for (int yy = y0; yy < y1; yy++) {
            uint32_t *row = s->color + (size_t)yy * s->w;
            for (int xx = x0; xx < x1; xx++) row[xx] = argb;
        }
        return;
    }
    if (a == 0) return;
    uint32_t ia = 255 - a;
    for (int yy = y0; yy < y1; yy++) {
        uint32_t *row = s->color + (size_t)yy * s->w;
        for (int xx = x0; xx < x1; xx++) {
            uint32_t d = row[xx];
            uint32_t r = (((argb >> 16) & 0xFF) * a + ((d >> 16) & 0xFF) * ia + 127) / 255;
            uint32_t g = (((argb >> 8) & 0xFF) * a + ((d >> 8) & 0xFF) * ia + 127) / 255;
            uint32_t bl = ((argb & 0xFF) * a + (d & 0xFF) * ia + 127) / 255;
            row[xx] = 0xFF000000u | (r << 16) | (g << 8) | bl;
        }
    }
}

void sw3d_rect_border(Sw3d *s, float x, float y, float w, float h, uint32_t argb, float t) {
    sw3d_rect(s, x, y, w, t, argb);
    sw3d_rect(s, x, y + h - t, w, t, argb);
    sw3d_rect(s, x, y, t, h, argb);
    sw3d_rect(s, x + w - t, y, t, h, argb);
}

/* Screen-space textured rectangle (HUD portraits, menu art). */
void sw3d_tex_rect(Sw3d *s, int atlas, int tile, float x, float y, float w, float h, uint32_t tint) {
    const uint32_t *tex = atlas == 0 ? atlasBlocks : atlasFaces;
    int tw = atlas == 0 ? ATLAS : FACES_ATLAS;
    int tilePx = atlas == 0 ? BLOCK_TILE : FACE_TILE;
    int grid = tw / tilePx;
    int tc = tile % grid, tr = tile / grid;
    int x0 = (int)floorf(x), y0 = (int)floorf(y), x1 = (int)ceilf(x + w), y1 = (int)ceilf(y + h);
    if (x0 < 0) x0 = 0; if (y0 < 0) y0 = 0;
    if (x1 > s->w) x1 = s->w; if (y1 > s->h) y1 = s->h;
    uint32_t tintC = tint ? tint : 0xFFFFFFFFu;
    for (int yy = y0; yy < y1; yy++) {
        for (int xx = x0; xx < x1; xx++) {
            float u = ((float)xx - x) / w, v = ((float)yy - y) / h;
            int tx = tc * tilePx + (int)(u * tilePx), ty = tr * tilePx + (int)(v * tilePx);
            if (tx < 0) tx = 0; if (ty < 0) ty = 0; if (tx >= tw) tx = tw - 1; if (ty >= tw) ty = tw - 1;
            uint32_t texel = tex[(size_t)ty * tw + tx];
            if ((texel >> 24) < 128) continue;
            uint32_t r = (uint32_t)((((texel >> 16) & 0xFF) * ((tintC >> 16) & 0xFF) + 127) / 255);
            uint32_t gch = (uint32_t)((((texel >> 8) & 0xFF) * ((tintC >> 8) & 0xFF) + 127) / 255);
            uint32_t bch = (uint32_t)(((texel & 0xFF) * (tintC & 0xFF) + 127) / 255);
            s->color[(size_t)yy * s->w + xx] = 0xFF000000u | (r << 16) | (gch << 8) | bch;
        }
    }
}

/* ---------------- text (built-in 5x7 font) ---------------- */
#include "font5x7.inc"

float sw3d_text_width(float scale, const char *utf8) {
    int s = (int)(scale + 0.5f); if (s < 1) s = 1;
    float w = 0;
    for (const char *p = utf8; *p; p++) w += 6.0f * s;
    return w - 1.0f * s;
}

void sw3d_text(Sw3d *s, float x, float y, float scale, uint32_t argb, const char *utf8) {
    if (!utf8) return;
    float cx = x;
    int intScale = (int)(scale + 0.5f); if (intScale < 1) intScale = 1;
    for (const char *p = utf8; *p; p++) {
        unsigned char c = (unsigned char)*p;
        if (c >= 'a' && c <= 'z') c = (unsigned char)(c - 32);
        if (c < 32 || c > 126) { cx += 6 * scale; continue; }
        const uint8_t *g = font5x7[c - 32];
        for (int row = 0; row < 7; row++) {
            uint8_t bits = g[row];
            for (int col = 0; col < 5; col++) {
                if (bits & (1u << (4 - col))) {
                    sw3d_rect(s, cx + col * intScale, y + row * intScale, (float)intScale, (float)intScale, argb);
                }
            }
        }
        cx += 6 * scale;
    }
}

int sw3d_project(Sw3d *s, v3 p, float *sx, float *sy) {
    v3 c; worldToCam(p, &c);
    if (c.z <= camNear) return 0;
    float f = 1.0f / camTanFov;
    *sx = (c.x * f / c.z * 0.5f + 0.5f) * s->w;
    *sy = (0.5f - c.y * f / c.z * 0.5f) * s->h;
    return 1;
}
