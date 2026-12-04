#version 450
layout(location = 0) in vec2 in_xy;
layout(location = 1) in vec2 in_z_unused;
layout(location = 2) in vec4 in_normal;
layout(push_constant) uniform Push { vec4 camera; vec4 extra; } pc;
layout(location = 0) out vec3 world_position;
layout(location = 1) out vec3 world_normal;
void main() {
    vec3 p = vec3(in_xy, in_z_unused.x);
    vec3 n = in_normal.xyz * 2.0 - 1.0;
    float cs = cos(pc.camera.w), sn = sin(pc.camera.w);
    world_position = vec3(p.x*cs+p.z*sn+pc.camera.y, p.y+1.65,
                          -p.x*sn+p.z*cs+pc.camera.z);
    world_normal = vec3(n.x*cs+n.z*sn, n.y, -n.x*sn+n.z*cs);
    float cp = cos(pc.extra.x), sp = sin(pc.extra.x);
    vec3 view = vec3(p.x, p.y*cp-p.z*sp, p.y*sp+p.z*cp);
    float near_z = 0.1, far_z = 100.0;
    gl_Position = vec4(view.x * 1.3 / pc.camera.x, -view.y * 1.3,
                       (view.z * far_z - near_z * far_z) / (far_z - near_z), view.z);
}
