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
/* Column-major, right-handed Vulkan projection (depth 0..1, inverted Y).
 * Returns 0 for an invalid frustum and leaves out unchanged. */
int en_perspective(float out[16], float vertical_fov_radians, float aspect,
                   float near_plane, float far_plane);
/* Intersection of a ray from a point lamp through a point on an object with
 * the floor plane y=0. Returns 0 if the ray cannot reach the floor. */
int en_floor_shadow(EnVec3 lamp, EnVec3 point, EnVec3 *intersection);

#endif
