#include "game/scene3d/corridor.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>

static EnVec3 sub(EnVec3 a, EnVec3 b) { return (EnVec3){a.x-b.x,a.y-b.y,a.z-b.z}; }
static EnVec3 cross(EnVec3 a, EnVec3 b) { return (EnVec3){a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x}; }
int main(void) {
    EnVertex3D mesh[54], sentinel = {{123,456,789},{0,0,0}};
    mesh[0] = sentinel;
    assert(en_corridor_mesh(mesh, 53, 2, 4, 3, 5) == 54);
    assert(mesh[0].position.x == sentinel.position.x);
    assert(en_corridor_mesh(mesh, 54, 2, 4, 3, 5) == 54);
    for (int i = 0; i < 54; i += 3) {
        EnVec3 n = cross(sub(mesh[i+1].position, mesh[i].position), sub(mesh[i+2].position, mesh[i].position));
        assert(n.x*mesh[i].normal.x + n.y*mesh[i].normal.y + n.z*mesh[i].normal.z > 0);
    }
    assert(mesh[53].position.z == 10);
    EnVertex3D box[36];
    assert(en_corridor_box(box, 36) == 36);
    for (int i = 0; i < 36; i += 3) {
        EnVec3 n = cross(sub(box[i+1].position, box[i].position), sub(box[i+2].position, box[i].position));
        assert(n.x*box[i].normal.x + n.y*box[i].normal.y + n.z*box[i].normal.z > 0);
    }
    assert(en_corridor_mesh(mesh, 54, 2, 0, 3, 5) == 0);
    assert(en_corridor_mesh(NULL, 0, 0, 4, 3, 5) == 0);
    EnVertex3D level[512];
    for (int k = 0; k < 2; ++k) {
        size_t needed = en_level_mesh(NULL, 0, k);
        assert(needed > 0 && needed <= 512);
        assert(en_level_mesh(level, needed-1, k) == needed);
        assert(en_level_mesh(level, 512, k) == needed);
        for (size_t i = 0; i < needed; i += 3) {
            EnVec3 n = cross(sub(level[i+1].position, level[i].position), sub(level[i+2].position, level[i].position));
            assert(n.x*level[i].normal.x + n.y*level[i].normal.y + n.z*level[i].normal.z > 0);
        }
    }
    assert(en_level_mesh(level, 512, 2) == 0);
    {
        EnVertex3D cabinet[108];
        assert(en_cabinet_mesh(cabinet, 108, 2.35f) == 108);
        assert(fabsf(cabinet[0].position.x - 1.30f) < 1e-5f);
        for (int i = 0; i < 108; i += 3) {
            EnVec3 n = cross(sub(cabinet[i+1].position, cabinet[i].position), sub(cabinet[i+2].position, cabinet[i].position));
            assert(n.x*cabinet[i].normal.x + n.y*cabinet[i].normal.y + n.z*cabinet[i].normal.z > 0);
        }
        assert(en_level_mesh(NULL, 0, 1) + 216 <= 768);
        assert(en_wire_mesh(NULL, 0) == 108);
        en_cabinet_mesh(cabinet, 108, 0);
        float min_x = 100, max_x = -100, max_y = 0, max_z = 0;
        for (int i = 0; i < 36; ++i) {
            min_x = fminf(min_x, cabinet[i].position.x); max_x = fmaxf(max_x, cabinet[i].position.x);
            max_y = fmaxf(max_y, cabinet[i].position.y); max_z = fmaxf(max_z, cabinet[i].position.z);
        }
        assert(min_x < -0.8f && max_x > 0.8f && max_y > 2.4f && max_z == 8.0f);
    }
    {
        const EnVertex3D *cached, *again;
        size_t n = en_level_cached(0, &cached);
        assert(n == en_level_mesh(NULL, 0, 0));
        assert(en_level_cached(0, &again) == n && cached == again);
        assert(en_level_cached(2, &again) == 0 && again == NULL);
        EnFrustum f;
        en_frustum_init(&f, 0, 0, 0, 0, 1.5f);
        EnVertex3D tri[3] = {{{-1,1,5},{0,0,1}}, {{1,1,5},{0,0,1}}, {{0,2,5},{0,0,1}}};
        assert(en_triangle_visible(&f, tri));
        for (int i = 0; i < 3; ++i) tri[i].position.z = -5;
        assert(!en_triangle_visible(&f, tri));
        for (int i = 0; i < 3; ++i) { tri[i].position.z = 5; tri[i].position.x = 20; }
        assert(!en_triangle_visible(&f, tri));
        tri[0].position.x = -20; tri[1].position.x = 20; tri[2].position.x = 0;
        assert(en_triangle_visible(&f, tri));
        for (int i = 0; i < 3; ++i) { tri[i].position.x = 0; tri[i].position.z = 99; }
        assert(en_triangle_visible(&f, tri));
        for (int i = 0; i < 3; ++i) tri[i].position.z = 105;
        assert(!en_triangle_visible(&f, tri));
        for (int i = 0; i < 3; ++i) { tri[i].position.x = 5; tri[i].position.z = 0; }
        en_frustum_init(&f, 0, 0, 1.57079632679f, 0, 1.5f);
        assert(en_triangle_visible(&f, tri));
        for (int i = 0; i < 3; ++i) { tri[i].position.x = 0; tri[i].position.y = 20; tri[i].position.z = 5; }
        en_frustum_init(&f, 0, 0, 0, 0, 1.5f);
        assert(!en_triangle_visible(&f, tri));
        en_frustum_init(&f, 0, 0, 0, 1.3f, 1.5f);
        assert(en_triangle_visible(&f, tri));
        for (int i = 0; i < 3; ++i) { tri[i].position.y = 1.65f; tri[i].position.z = 0.05f; }
        tri[2].position.z = 1.0f;
        en_frustum_init(&f, 0, 0, 0, 0, 1.5f);
        assert(en_triangle_visible(&f, tri));
        en_frustum_init(&f, 0, 24, 0, 0, 1.5f);
        size_t visible = 0;
        for (size_t i = 0; i < n; i += 3) visible += (size_t)en_triangle_visible(&f, cached+i);
        assert(visible > 0 && visible < n / 3 * 3 / 4);
        printf("frustum: %zu/%zu triangles retained\n", visible, n/3);
    }
    float m[16] = {0};
    assert(en_perspective(m, 1.0f, 1.5f, 0.1f, 100.f));
    float zn = (m[10]*-0.1f + m[14]) / 0.1f;
    float zf = (m[10]*-100.f + m[14]) / 100.f;
    assert(fabsf(zn) < 1e-5f && fabsf(zf-1) < 1e-5f && m[5] < 0);
    assert(!en_perspective(m, 1, 0, 0.1f, 100));
    float view[16], vp[16];
    EnVec3 eye = {0, 1.5f, 1}, target = {0, 1.5f, 2}, up = {0, 1, 0};
    assert(en_look_at(view, eye, target, up));
    assert(fabsf(view[12]) < 1e-6f && fabsf(view[13] + 1.5f) < 1e-6f && fabsf(view[14] - 1) < 1e-6f);
    en_mat4_mul(vp, m, view);
    assert(vp[11] > 0); /* World +Z points forward into the camera. */
    assert(!en_look_at(view, eye, eye, up));
    assert(!en_look_at(view, eye, target, (EnVec3){0,0,1}));
    EnVec3 s = {0,0,0};
    assert(en_floor_shadow((EnVec3){0,3,0}, (EnVec3){1,1,2}, &s));
    assert(fabsf(s.x-1.5f) < 1e-5f && fabsf(s.z-3.f) < 1e-5f && s.y == 0);
    assert(!en_floor_shadow((EnVec3){0,1,0}, (EnVec3){1,1,2}, &s));
    puts("corridor 3D geometry OK");
    return 0;
}
