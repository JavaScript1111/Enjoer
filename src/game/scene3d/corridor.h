#ifndef ENJOER_CORRIDOR_3D_H
#define ENJOER_CORRIDOR_3D_H

#include <stddef.h>

typedef struct { float x, y, z; } EnVec3;
typedef struct { EnVec3 position, normal; } EnVertex3D;

/* An inward-facing corridor along +Z. Coordinates are in metres, with the
 * floor at y=0. Writes a triangle list, or returns the required vertex count
 * without writing anything when capacity is insufficient. */
size_t en_corridor_mesh(EnVertex3D *out, size_t capacity, unsigned sections,
                        float width, float height, float section_length);
/* A box used as a physical obstacle and light occluder. 36 vertices. */
size_t en_corridor_box(EnVertex3D *out, size_t capacity);
/* Column-major, right-handed Vulkan projection (depth 0..1, inverted Y).
 * Returns 0 for an invalid frustum and leaves out unchanged. */
int en_perspective(float out[16], float vertical_fov_radians, float aspect,
                   float near_plane, float far_plane);
/* Right-handed view matrix: the camera looks from eye towards target.
 * Returns 0 for coincident points or a parallel up vector. */
int en_look_at(float out[16], EnVec3 eye, EnVec3 target, EnVec3 up);
/* Column-major matrix product out = a * b; out may alias an input. */
void en_mat4_mul(float out[16], const float a[16], const float b[16]);
/* Intersection of a ray from a point lamp through a point on an object with
 * the floor plane y=0. Returns 0 if the ray cannot reach the floor. */
int en_floor_shadow(EnVec3 lamp, EnVec3 point, EnVec3 *intersection);

#endif
