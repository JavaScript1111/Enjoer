/* PC software fallback for the 3D mesh. Triangles are clipped at the near
 * plane and sorted back-to-front; Vulkan uses hardware depth testing instead. */
#include "game/scene3d/corridor.h"
typedef struct { float x, y, z; } PcPoint3;
typedef struct { PcPoint3 p[3]; float depth; uint32_t color; } PcSceneTri;
static int pc_scene_compare(const void *a, const void *b) {
    float d = ((const PcSceneTri *)b)->depth - ((const PcSceneTri *)a)->depth;
    return (d > 0) - (d < 0);
}
static void pc_corridor(const DSCmd *scene) {
    EnVertex3D mesh[16 * 24 + 6 + 36];
    PcSceneTri triangles[16 * 8 + 2 + 12];
    size_t n = en_corridor_mesh(mesh, sizeof(mesh)/sizeof(mesh[0]), 16, 4, 3, 3);
    n += en_corridor_box(mesh + n, sizeof(mesh)/sizeof(mesh[0]) - n);
    size_t nt = 0;
    float cs = cosf(scene->v.corridor.yaw), sn = sinf(scene->v.corridor.yaw);
    float lz = floorf(scene->v.corridor.z / 6.0f) * 6.0f + 3.0f;
    for (size_t i = 0; i < n; i += 3) {
        PcSceneTri *t = &triangles[nt++];
        float wx = 0, wy = 0, wz = 0;
        for (int j = 0; j < 3; ++j) {
            EnVec3 p = mesh[i+j].position;
            float dx = p.x - scene->v.corridor.x, dz = p.z - scene->v.corridor.z;
            t->p[j] = (PcPoint3){dx*cs-dz*sn, p.y-1.65f, dx*sn+dz*cs};
            wx += p.x/3; wy += p.y/3; wz += p.z/3;
        }
        t->depth = (t->p[0].z + t->p[1].z + t->p[2].z)/3;
        float dx = -wx, dy = 2.85f-wy, dz = lz-wz;
        float d2 = fmaxf(dx*dx+dy*dy+dz*dz, 0.01f);
        EnVec3 normal = mesh[i].normal;
        float diffuse = fmaxf(0, (normal.x*dx+normal.y*dy+normal.z*dz)/sqrtf(d2));
        float light = fminf(1, 0.075f + 6.5f*diffuse/(1+d2));
        unsigned r = (unsigned)(255*0.36f*light), g = (unsigned)(255*0.35f*light), b = (unsigned)(255*0.33f*light);
        t->color = r | (g<<8) | (b<<16) | 0xff000000u;
    }
    qsort(triangles, nt, sizeof(triangles[0]), pc_scene_compare);
    for (size_t i = 0; i < nt; ++i) {
        /* Sutherland-Hodgman against z=0.1 to avoid division by zero. */
        PcPoint3 clipped[4]; int count = 0;
        for (int j = 0; j < 3; ++j) {
            PcPoint3 a = triangles[i].p[j], b = triangles[i].p[(j+1)%3];
            int ai = a.z >= 0.1f, bi = b.z >= 0.1f;
            if (ai) clipped[count++] = a;
            if (ai != bi) {
                float t = (0.1f-a.z)/(b.z-a.z);
                clipped[count++] = (PcPoint3){a.x+t*(b.x-a.x), a.y+t*(b.y-a.y), 0.1f};
            }
        }
        GeoVert v[4];
        for (int j = 0; j < count; ++j) {
            float scale = 0.65f * pc_fb_h / clipped[j].z;
            v[j] = (GeoVert){pc_fb_w*0.5f + clipped[j].x*scale,
                             pc_fb_h*0.5f - clipped[j].y*scale, 0, 0, triangles[i].color};
        }
        for (int j = 1; j+1 < count; ++j) pc_tri(0, NULL, 0, 0, v[0], v[j], v[j+1]);
    }
}
