#version 450
// World-space vertices; Vulkan's perspective divide operates on gl_Position.w.
layout(location = 0) in vec3 in_position;
layout(location = 1) in vec3 in_normal;
layout(push_constant) uniform Camera { mat4 view_projection; } camera;
layout(location = 0) out vec3 world_position;
layout(location = 1) out vec3 world_normal;
void main() {
    world_position = in_position;
    world_normal = in_normal;
    gl_Position = camera.view_projection * vec4(in_position, 1.0);
}
