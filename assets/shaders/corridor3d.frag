#version 450
layout(location = 0) in vec3 world_position;
layout(location = 1) in vec3 world_normal;
layout(location = 0) out vec4 color;
// Initial stationary point light. Shadow mapping and material textures require
// a depth attachment and descriptor-backed resources in the future pipeline.
void main() {
    vec3 light_delta = vec3(0.0, 2.8, 4.0) - world_position;
    float d2 = max(dot(light_delta, light_delta), 0.01);
    float diffuse = max(dot(normalize(world_normal), normalize(light_delta)), 0.0);
    float intensity = 0.08 + 6.0 * diffuse / (1.0 + d2);
    color = vec4(vec3(0.38, 0.36, 0.32) * intensity, 1.0);
}
