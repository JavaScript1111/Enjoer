#include "corridor.h"
#include <math.h>
#include <stdint.h>
#include <string.h>

static void quad(EnVertex3D *v, EnVec3 a, EnVec3 b, EnVec3 c, EnVec3 d, EnVec3 n) {
    v[0] = (EnVertex3D){a, n}; v[1] = (EnVertex3D){b, n}; v[2] = (EnVertex3D){c, n};
    v[3] = (EnVertex3D){a, n}; v[4] = (EnVertex3D){c, n}; v[5] = (EnVertex3D){d, n};
}

size_t en_corridor_mesh(EnVertex3D *out, size_t capacity, unsigned sections,
                        float width, float height, float length) {
    if (!sections || sections > 4096 || !isfinite(width) || !isfinite(height) || !isfinite(length) ||
        width <= 0 || height <= 0 || length <= 0 || !isfinite(length * (float)sections)) return 0;
    size_t required = (size_t)sections * 24 + 6;
    if (!out || capacity < required) return required;
    float x = width * 0.5f;
    size_t at = 0;
    for (unsigned i = 0; i < sections; ++i) {
        float z0 = (float)i * length, z1 = (float)(i + 1) * length;
        quad(out + at, (EnVec3){-x,0,z0}, (EnVec3){-x,0,z1}, (EnVec3){x,0,z1}, (EnVec3){x,0,z0}, (EnVec3){0,1,0}); at += 6;
        quad(out + at, (EnVec3){-x,height,z0}, (EnVec3){x,height,z0}, (EnVec3){x,height,z1}, (EnVec3){-x,height,z1}, (EnVec3){0,-1,0}); at += 6;
        quad(out + at, (EnVec3){-x,0,z0}, (EnVec3){-x,height,z0}, (EnVec3){-x,height,z1}, (EnVec3){-x,0,z1}, (EnVec3){1,0,0}); at += 6;
        quad(out + at, (EnVec3){x,0,z0}, (EnVec3){x,0,z1}, (EnVec3){x,height,z1}, (EnVec3){x,height,z0}, (EnVec3){-1,0,0}); at += 6;
    }
    float end = (float)sections * length;
    quad(out + at, (EnVec3){-x,0,end}, (EnVec3){-x,height,end}, (EnVec3){x,height,end}, (EnVec3){x,0,end}, (EnVec3){0,0,-1});
    return required;
}

static void box_quad(EnVertex3D *v, EnVec3 a, EnVec3 b, EnVec3 c, EnVec3 d, EnVec3 n) {
    quad(v, a, d, c, b, n);
}
size_t en_corridor_box(EnVertex3D *out, size_t capacity) {
    if (!out || capacity < 36) return 36;
    const float x0=0.65f, x1=1.25f, y0=0, y1=2.2f, z0=10, z1=10.7f;
    box_quad(out,    (EnVec3){x0,y0,z0},(EnVec3){x1,y0,z0},(EnVec3){x1,y1,z0},(EnVec3){x0,y1,z0},(EnVec3){0,0,-1});
    box_quad(out+6,  (EnVec3){x1,y0,z1},(EnVec3){x0,y0,z1},(EnVec3){x0,y1,z1},(EnVec3){x1,y1,z1},(EnVec3){0,0,1});
    box_quad(out+12, (EnVec3){x0,y0,z1},(EnVec3){x0,y0,z0},(EnVec3){x0,y1,z0},(EnVec3){x0,y1,z1},(EnVec3){-1,0,0});
    box_quad(out+18, (EnVec3){x1,y0,z0},(EnVec3){x1,y0,z1},(EnVec3){x1,y1,z1},(EnVec3){x1,y1,z0},(EnVec3){1,0,0});
    box_quad(out+24, (EnVec3){x0,y1,z0},(EnVec3){x1,y1,z0},(EnVec3){x1,y1,z1},(EnVec3){x0,y1,z1},(EnVec3){0,1,0});
    box_quad(out+30, (EnVec3){x0,y0,z1},(EnVec3){x1,y0,z1},(EnVec3){x1,y0,z0},(EnVec3){x0,y0,z0},(EnVec3){0,-1,0});
    return 36;
}

static void scene_box(EnVertex3D *v, float x0, float y0, float z0, float x1, float y1, float z1) {
    box_quad(v,    (EnVec3){x0,y0,z0}, (EnVec3){x1,y0,z0}, (EnVec3){x1,y1,z0}, (EnVec3){x0,y1,z0}, (EnVec3){0,0,-1});
    box_quad(v+6,  (EnVec3){x1,y0,z1}, (EnVec3){x0,y0,z1}, (EnVec3){x0,y1,z1}, (EnVec3){x1,y1,z1}, (EnVec3){0,0,1});
    box_quad(v+12, (EnVec3){x0,y0,z1}, (EnVec3){x0,y0,z0}, (EnVec3){x0,y1,z0}, (EnVec3){x0,y1,z1}, (EnVec3){-1,0,0});
    box_quad(v+18, (EnVec3){x1,y0,z0}, (EnVec3){x1,y0,z1}, (EnVec3){x1,y1,z1}, (EnVec3){x1,y1,z0}, (EnVec3){1,0,0});
    box_quad(v+24, (EnVec3){x0,y1,z0}, (EnVec3){x1,y1,z0}, (EnVec3){x1,y1,z1}, (EnVec3){x0,y1,z1}, (EnVec3){0,1,0});
    box_quad(v+30, (EnVec3){x0,y0,z1}, (EnVec3){x1,y0,z1}, (EnVec3){x1,y0,z0}, (EnVec3){x0,y0,z0}, (EnVec3){0,-1,0});
}

size_t en_level_mesh(EnVertex3D *out, size_t capacity, int level) {
    if (level != 0 && level != 1) return 0;
    size_t required = level == 0 ? 16 * 24 + 6 + 36 + 12 + 36 : 2 * 24 + 6 + 6 + 6 * 36 + 6 * 6 + 8 * 6 + 2 * 36;
    if (!out || capacity < required) return required;
    size_t n = en_corridor_mesh(out, capacity, level == 0 ? 16 : 2,
                                level == 0 ? 4.0f : 8.0f, 3.0f, level == 0 ? 3.0f : 4.0f);
    float half = level == 0 ? 2.0f : 4.0f;
    quad(out+n, (EnVec3){-half,0,0}, (EnVec3){half,0,0}, (EnVec3){half,3,0},
         (EnVec3){-half,3,0}, (EnVec3){0,0,1}); n += 6;
    if (level == 0) {
        n += en_corridor_box(out+n, capacity-n);
        /* Door is slightly in front of the wall. */
        quad(out+n, (EnVec3){-0.8f,0,47.98f}, (EnVec3){-0.8f,2.4f,47.98f},
             (EnVec3){0.8f,2.4f,47.98f}, (EnVec3){0.8f,0,47.98f}, (EnVec3){0,0,-1}); n += 6;
        scene_box(out+n, 0.48f,0.94f,47.90f, 0.58f,1.04f,47.98f); n += 36;
    } else {
        /* Replace the end wall with a doorway into a narrow passage. */
        quad(out+48, (EnVec3){-4,0,8}, (EnVec3){-4,3,8}, (EnVec3){-0.8f,3,8}, (EnVec3){-0.8f,0,8}, (EnVec3){0,0,-1});
        quad(out+n, (EnVec3){0.8f,0,8}, (EnVec3){0.8f,3,8}, (EnVec3){4,3,8}, (EnVec3){4,0,8}, (EnVec3){0,0,-1}); n += 6;
        quad(out+n, (EnVec3){-0.8f,2.4f,8}, (EnVec3){-0.8f,3,8}, (EnVec3){0.8f,3,8}, (EnVec3){0.8f,2.4f,8}, (EnVec3){0,0,-1}); n += 6;
        quad(out+n, (EnVec3){-0.8f,0,8}, (EnVec3){-0.8f,0,14}, (EnVec3){0.8f,0,14}, (EnVec3){0.8f,0,8}, (EnVec3){0,1,0}); n += 6;
        quad(out+n, (EnVec3){-0.8f,2.4f,8}, (EnVec3){0.8f,2.4f,8}, (EnVec3){0.8f,2.4f,14}, (EnVec3){-0.8f,2.4f,14}, (EnVec3){0,-1,0}); n += 6;
        quad(out+n, (EnVec3){-0.8f,0,8}, (EnVec3){-0.8f,2.4f,8}, (EnVec3){-0.8f,2.4f,14}, (EnVec3){-0.8f,0,14}, (EnVec3){1,0,0}); n += 6;
        quad(out+n, (EnVec3){0.8f,0,8}, (EnVec3){0.8f,0,14}, (EnVec3){0.8f,2.4f,14}, (EnVec3){0.8f,2.4f,8}, (EnVec3){-1,0,0}); n += 6;
        scene_box(out+n, 2.5f,0,5.8f, 3.6f,2.2f,7.0f); n += 36;
        scene_box(out+n, -2.7f,0.75f,3.4f, -0.7f,0.9f,4.8f); n += 36;
        scene_box(out+n, -2.6f,0,3.5f, -2.4f,0.75f,3.7f); n += 36;
        scene_box(out+n, -1.0f,0,3.5f, -0.8f,0.75f,3.7f); n += 36;
        scene_box(out+n, -2.6f,0,4.5f, -2.4f,0.75f,4.7f); n += 36;
        scene_box(out+n, -1.0f,0,4.5f, -0.8f,0.75f,4.7f); n += 36;
        /* Room beyond the passage, with an open entrance. */
        quad(out+n, (EnVec3){-4,0,14}, (EnVec3){-4,0,22}, (EnVec3){4,0,22}, (EnVec3){4,0,14}, (EnVec3){0,1,0}); n += 6;
        quad(out+n, (EnVec3){-4,3,14}, (EnVec3){4,3,14}, (EnVec3){4,3,22}, (EnVec3){-4,3,22}, (EnVec3){0,-1,0}); n += 6;
        quad(out+n, (EnVec3){-4,0,14}, (EnVec3){-4,3,14}, (EnVec3){-4,3,22}, (EnVec3){-4,0,22}, (EnVec3){1,0,0}); n += 6;
        quad(out+n, (EnVec3){4,0,14}, (EnVec3){4,0,22}, (EnVec3){4,3,22}, (EnVec3){4,3,14}, (EnVec3){-1,0,0}); n += 6;
        quad(out+n, (EnVec3){-4,0,22}, (EnVec3){-4,3,22}, (EnVec3){4,3,22}, (EnVec3){4,0,22}, (EnVec3){0,0,-1}); n += 6;
        quad(out+n, (EnVec3){-4,0,14}, (EnVec3){-0.8f,0,14}, (EnVec3){-0.8f,3,14}, (EnVec3){-4,3,14}, (EnVec3){0,0,1}); n += 6;
        quad(out+n, (EnVec3){0.8f,0,14}, (EnVec3){4,0,14}, (EnVec3){4,3,14}, (EnVec3){0.8f,3,14}, (EnVec3){0,0,1}); n += 6;
        quad(out+n, (EnVec3){-0.8f,2.4f,14}, (EnVec3){0.8f,2.4f,14}, (EnVec3){0.8f,3,14}, (EnVec3){-0.8f,3,14}, (EnVec3){0,0,1}); n += 6;
        scene_box(out+n, -2.25f,1.1f,21.85f, -1.75f,1.6f,22.0f); n += 36;
        scene_box(out+n, 1.75f,1.1f,21.85f, 2.25f,1.6f,22.0f); n += 36;
    }
    return n;
}

size_t en_cabinet_mesh(EnVertex3D *out, size_t capacity, float offset) {
    const size_t count = 3 * 36;
    if (!out || capacity < count) return count;
    scene_box(out, offset-1.05f,0,7.05f, offset+1.05f,2.48f,8.0f);
    scene_box(out+36, offset-1.09f,2.40f,7.0f, offset+1.09f,2.5f,8.0f);
    scene_box(out+72, offset-0.08f,1.04f,6.99f, offset+0.08f,1.22f,7.04f);
    return count;
}

size_t en_wire_mesh(EnVertex3D *out, size_t capacity) {
    const size_t count = 3 * 36;
    if (!out || capacity < count) return count;
    scene_box(out, -2.04f,0.08f,21.83f, -1.96f,1.12f,21.90f);
    scene_box(out+36, -2.04f,0.06f,21.83f, 2.04f,0.14f,21.90f);
    scene_box(out+72, 1.96f,0.08f,21.83f, 2.04f,1.12f,21.90f);
    return count;
}

size_t en_level_cached(int level, const EnVertex3D **mesh) {
    static EnVertex3D cache[2][768];
    static size_t count[2];
    if (!mesh) return 0;
    *mesh = NULL;
    if (level < 0 || level > 1) return 0;
    if (!count[level]) {
        size_t n = en_level_mesh(NULL, 0, level);
        if (!n || n > sizeof(cache[level]) / sizeof(cache[level][0])) return 0;
        count[level] = en_level_mesh(cache[level], n, level);
    }
    *mesh = cache[level];
    return count[level];
}

void en_frustum_init(EnFrustum *f, float x, float z, float yaw, float pitch, float aspect) {
    f->x = x; f->z = z; f->cy = cosf(yaw); f->sy = sinf(yaw);
    f->cp = cosf(pitch); f->sp = sinf(pitch); f->aspect = aspect;
}
EnVec3 en_view_point(const EnFrustum *f, EnVec3 p) {
    float dx = p.x-f->x, dz = p.z-f->z;
    float x = dx*f->cy-dz*f->sy, z = dx*f->sy+dz*f->cy, y = p.y-1.65f;
    return (EnVec3){x, y*f->cp-z*f->sp, y*f->sp+z*f->cp};
}
int en_triangle_visible(const EnFrustum *f, const EnVertex3D *triangle) {
    unsigned outside = 63;
    for (int i = 0; i < 3; ++i) {
        EnVec3 p = en_view_point(f, triangle[i].position);
        float x = p.x*1.3f, y = p.y*1.3f, w = p.z;
        unsigned mask = 0;
        /* Keep triangles crossing a plane; the GPU clips them. */
        if (x < -f->aspect*w - 0.0001f) mask |= 1;
        if (x >  f->aspect*w + 0.0001f) mask |= 2;
        if (y < -w - 0.0001f) mask |= 4;
        if (y >  w + 0.0001f) mask |= 8;
        if (w < 0.1f - 0.0001f) mask |= 16;
        if (w > 100.0f + 0.0001f) mask |= 32;
        outside &= mask;
    }
    return outside == 0;
}

int en_perspective(float out[16], float fov, float aspect, float near_plane, float far_plane) {
    if (!out || !isfinite(fov) || !isfinite(aspect) || !isfinite(near_plane) || !isfinite(far_plane) ||
        fov <= 0 || fov >= 3.14159265f || aspect <= 0 || near_plane <= 0 || far_plane <= near_plane) return 0;
    float f = 1.0f / tanf(fov * 0.5f);
    if (!isfinite(f)) return 0;
    float m[16] = {0};
    m[0] = f / aspect; m[5] = -f;
    m[10] = far_plane / (near_plane - far_plane);
    m[11] = -1.0f;
    m[14] = far_plane * near_plane / (near_plane - far_plane);
    memcpy(out, m, sizeof m);
    return 1;
}

static float dot(EnVec3 a, EnVec3 b) { return a.x*b.x + a.y*b.y + a.z*b.z; }
static EnVec3 cross3(EnVec3 a, EnVec3 b) {
    return (EnVec3){a.y*b.z-a.z*b.y, a.z*b.x-a.x*b.z, a.x*b.y-a.y*b.x};
}
static int unit(EnVec3 *a) {
    float n = sqrtf(dot(*a, *a));
    if (!isfinite(n) || n < 1e-6f) return 0;
    a->x /= n; a->y /= n; a->z /= n;
    return 1;
}
int en_look_at(float out[16], EnVec3 eye, EnVec3 target, EnVec3 up) {
    if (!out || !isfinite(eye.x) || !isfinite(eye.y) || !isfinite(eye.z)) return 0;
    EnVec3 forward = {target.x-eye.x, target.y-eye.y, target.z-eye.z};
    if (!unit(&forward)) return 0;
    EnVec3 side = cross3(forward, up);
    if (!unit(&side)) return 0;
    EnVec3 vertical = cross3(side, forward);
    float m[16] = {
        side.x, vertical.x, -forward.x, 0,
        side.y, vertical.y, -forward.y, 0,
        side.z, vertical.z, -forward.z, 0,
        -dot(side,eye), -dot(vertical,eye), dot(forward,eye), 1
    };
    for (int i = 0; i < 16; ++i) if (!isfinite(m[i])) return 0;
    memcpy(out, m, sizeof m);
    return 1;
}
void en_mat4_mul(float out[16], const float a[16], const float b[16]) {
    float m[16];
    for (int c = 0; c < 4; ++c)
        for (int r = 0; r < 4; ++r) {
            m[c*4+r] = 0;
            for (int k = 0; k < 4; ++k) m[c*4+r] += a[k*4+r]*b[c*4+k];
        }
    memcpy(out, m, sizeof m);
}

int en_floor_shadow(EnVec3 lamp, EnVec3 point, EnVec3 *intersection) {
    if (!intersection || !isfinite(lamp.x) || !isfinite(lamp.y) || !isfinite(lamp.z) ||
        !isfinite(point.x) || !isfinite(point.y) || !isfinite(point.z) ||
        lamp.y <= point.y || point.y < 0.0f) return 0;
    float t = lamp.y / (lamp.y - point.y);
    EnVec3 shadow = {lamp.x + t * (point.x - lamp.x), 0, lamp.z + t * (point.z - lamp.z)};
    if (!isfinite(shadow.x) || !isfinite(shadow.z)) return 0;
    *intersection = shadow;
    return 1;
}
