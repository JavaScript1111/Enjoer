#ifndef ENJOER_CORRIDOR_3D_H
#define ENJOER_CORRIDOR_3D_H

#include <stddef.h>

typedef struct { float x, y, z; } EnVec3;
typedef struct { EnVec3 position, normal; } EnVertex3D;

/* Return vertex count; write only when capacity is sufficient. */
size_t en_corridor_mesh(EnVertex3D *out, size_t capacity, unsigned sections,
                        float width, float height, float section_length);
/* A box used as a physical obstacle and light occluder. 36 vertices. */
size_t en_corridor_box(EnVertex3D *out, size_t capacity);
/* Create either the corridor (0) or the abandoned room (1). */
size_t en_level_mesh(EnVertex3D *out, size_t capacity, int level);
/* Movable cabinet and its trim. */
size_t en_cabinet_mesh(EnVertex3D *out, size_t capacity, float offset);
/* Connected wire between the two wall buttons. */
size_t en_wire_mesh(EnVertex3D *out, size_t capacity);
/* Static level meshes are initialized on the render thread. */
size_t en_level_cached(int level, const EnVertex3D **mesh);

typedef struct {
    float x, z, cy, sy, cp, sp, aspect;
} EnFrustum;
/* The frustum matches the 3D vertex shader. */
void en_frustum_init(EnFrustum *f, float x, float z, float yaw, float pitch, float aspect);
EnVec3 en_view_point(const EnFrustum *f, EnVec3 p);
int en_triangle_visible(const EnFrustum *f, const EnVertex3D *triangle);

/* Column-major Vulkan perspective matrix. */
int en_perspective(float out[16], float vertical_fov_radians, float aspect,
                   float near_plane, float far_plane);
/* Right-handed view matrix. */
int en_look_at(float out[16], EnVec3 eye, EnVec3 target, EnVec3 up);
/* Column-major matrix product out = a * b; out may alias an input. */
void en_mat4_mul(float out[16], const float a[16], const float b[16]);
/* Project a point shadow onto the floor. */
int en_floor_shadow(EnVec3 lamp, EnVec3 point, EnVec3 *intersection);

#endif
