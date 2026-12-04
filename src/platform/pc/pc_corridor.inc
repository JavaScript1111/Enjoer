/* Project the scene in software on PC. */
#include "game/scene3d/corridor.h"
typedef struct { float x, y, z; } PcPoint3;
typedef struct { PcPoint3 p[3]; float depth; uint32_t color; } PcSceneTri;
static int pc_scene_compare(const void *a, const void *b) {
    float d = ((const PcSceneTri *)b)->depth - ((const PcSceneTri *)a)->depth;
    return (d > 0) - (d < 0);
}
static void pc_corridor(const DSCmd *scene) {
    /* Clear before drawing translucent edge samples. */
    for (size_t i = 0; i < (size_t)pc_fb_w * (size_t)pc_fb_h; ++i) pc_fb[i] = 0xff050403u;
    const EnVertex3D *mesh;
    PcSceneTri triangles[768 / 3 + 1];
    size_t n = en_level_cached(scene->v.corridor.level, &mesh), nt = 0;
    EnVertex3D combined[768];
    if (scene->v.corridor.level == 1 && n + 108 + 108 <= 768) {
        memcpy(combined, mesh, n * sizeof(*mesh));
        n += en_cabinet_mesh(combined + n, 768 - n, scene->v.corridor.cabinet);
        if (scene->v.corridor.wire == 2) n += en_wire_mesh(combined + n, 768 - n);
        mesh = combined;
    }
    EnFrustum frustum;
    en_frustum_init(&frustum, scene->v.corridor.x, scene->v.corridor.z,
                    scene->v.corridor.yaw, scene->v.corridor.pitch, (float)pc_fb_w / pc_fb_h);
    float cs = cosf(scene->v.corridor.yaw), sn = sinf(scene->v.corridor.yaw);
    float cp = cosf(scene->v.corridor.pitch), sp = sinf(scene->v.corridor.pitch);
    for (size_t i = 0; i < n; i += 3) {
        if (!en_triangle_visible(&frustum, mesh+i)) continue;
        PcSceneTri *t = &triangles[nt++];
        float wx = 0, wy = 0, wz = 0;
        for (int j = 0; j < 3; ++j) {
            EnVec3 p = mesh[i+j].position;
            float dx = p.x - scene->v.corridor.x, dz = p.z - scene->v.corridor.z;
            float y = p.y-1.65f, z = dx*sn+dz*cs;
            t->p[j] = (PcPoint3){dx*cs-dz*sn, y*cp-z*sp, y*sp+z*cp};
            wx += p.x/3; wy += p.y/3; wz += p.z/3;
        }
        t->depth = (t->p[0].z + t->p[1].z + t->p[2].z)/3;
        float dx = -wx, dy = 2.85f-wy;
        float light = 0.11f, section = floorf(wz / 6.0f) * 6.0f + 3.0f;
        EnVec3 normal = mesh[i].normal;
        for (int lamp = -1; lamp <= 1; ++lamp) {
            float dz = section + 6.0f * lamp - wz;
            float d2 = fmaxf(dx*dx+dy*dy+dz*dz, 0.01f), d = sqrtf(d2);
            float diffuse = fmaxf(0, (normal.x*dx+normal.y*dy+normal.z*dz)/d);
            float fade = fmaxf(0, fminf(1, (7.5f - d) / 2.0f));
            light += 7.0f * diffuse * fade / (1+d2);
        }
        light = fminf(1, light);
        unsigned r = (unsigned)(255*0.36f*light), g = (unsigned)(255*0.35f*light), b = (unsigned)(255*0.33f*light);
        if (scene->v.corridor.level == 0 && fabsf(mesh[i].position.z - 47.98f) < 0.001f) {
            r = (unsigned)(70*light); g = (unsigned)(48*light); b = (unsigned)(35*light);
        }
        if (scene->v.corridor.level == 0 && wz >= 47.89f && wz < 47.98f && wx > 0.47f && wx < 0.59f && wy > 0.93f && wy < 1.05f) {
            r = (unsigned)(160*light); g = (unsigned)(150*light); b = (unsigned)(120*light);
        }
        if (scene->v.corridor.level == 1 && wy < 2.3f && (wx > 2.4f || (wx < -0.6f && wz > 3.3f && wz < 4.9f && wy > 0.005f))) {
            r = (unsigned)(85*light); g = (unsigned)(65*light); b = (unsigned)(47*light);
        }
        if (scene->v.corridor.level == 1 && wz >= 6.98f && wz <= 8.001f && wy < 2.51f &&
            wx >= scene->v.corridor.cabinet - 1.10f && wx <= scene->v.corridor.cabinet + 1.10f) {
            r = (unsigned)(105*light); g = (unsigned)(70*light); b = (unsigned)(40*light);
        }
        if (scene->v.corridor.level == 1 && wz > 21.82f && wy > 1.09f && wy < 1.61f && fabsf(fabsf(wx)-2.0f) < 0.26f) {
            int active = wx < 0 ? scene->v.corridor.wire >= 1 : scene->v.corridor.wire >= 2;
            r = (unsigned)((active ? 65 : 160)*light); g = (unsigned)((active ? 165 : 45)*light); b = (unsigned)(35*light);
        }
        if (scene->v.corridor.level == 1 && scene->v.corridor.wire == 2 && wz > 21.82f && wz < 21.91f && wy < 1.13f && fabsf(wx) < 2.05f) {
            r = g = b = (unsigned)(22*light);
        }
        float camera_dx = wx - scene->v.corridor.x, camera_dy = wy - 1.65f, camera_dz = wz - scene->v.corridor.z;
        float distance = sqrtf(camera_dx*camera_dx + camera_dy*camera_dy + camera_dz*camera_dz);
        float fade = fmaxf(0, fminf(1, (distance - 60.0f) / 35.0f));
        fade = fade*fade*(3.0f - 2.0f*fade);
        float fog = expf(-0.038f * distance) * (1.0f-fade);
        r = (unsigned)(3.0f + (r - 3.0f) * fog);
        g = (unsigned)(4.0f + (g - 4.0f) * fog);
        b = (unsigned)(5.0f + (b - 5.0f) * fog);
        t->color = r | (g<<8) | (b<<16) | 0xff000000u;
    }
    qsort(triangles, nt, sizeof(triangles[0]), pc_scene_compare);
    for (size_t i = 0; i < nt; ++i) {
        /* Clip at the near plane. */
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
