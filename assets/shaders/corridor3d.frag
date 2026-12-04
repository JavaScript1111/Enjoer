#version 450
layout(location = 0) in vec3 world_position;
layout(location = 1) in vec3 world_normal;
layout(push_constant) uniform Push { vec4 camera; vec4 extra; } pc;
layout(location = 0) out vec4 color;

// Segment-vs-box occlusion for a real 3D pillar. Multiple samples across
// the ceiling fixture approximate an area light and its soft penumbra.
float visible(vec3 point, vec3 lamp) {
    vec3 ray = lamp - point;
    vec3 inv = 1.0 / (ray + vec3(0.000001));
    vec3 a = (vec3(0.65, 0.0, 10.0) - point) * inv;
    vec3 b = (vec3(1.25, 2.2, 10.7) - point) * inv;
    vec3 lo = min(a,b), hi = max(a,b);
    float enter = max(max(lo.x,lo.y),lo.z);
    float leave = min(min(hi.x,hi.y),hi.z);
    return (leave >= max(enter, 0.0) && enter < 0.999 && leave > 0.001) ? 0.0 : 1.0;
}
float light_from(vec3 p, vec3 n, float z) {
    vec3 lamp = vec3(0.0, 2.85, z);
    vec3 delta = lamp - p;
    float d2 = max(dot(delta, delta), 0.01);
    float diffuse = max(dot(n, normalize(delta)), 0.0);
    vec3 offset = n * 0.015;
    float shade = (visible(p+offset,lamp) + visible(p+offset,lamp+vec3(0.25,0,0)) +
                   visible(p+offset,lamp-vec3(0.25,0,0)) + visible(p+offset,lamp+vec3(0,0,0.25)) +
                   visible(p+offset,lamp-vec3(0,0,0.25))) * 0.2;
    float flicker = 0.92 + 0.08*sin(pc.extra.x*9.0 + z);
    return 7.0 * diffuse * shade * flicker / (1.0+d2);
}
void main() {
    vec3 p = world_position, n = normalize(world_normal);
    float section = floor(p.z / 6.0) * 6.0 + 3.0;
    float illumination = 0.075 + light_from(p,n,section) + light_from(p,n,section+6.0) + light_from(p,n,section-6.0);
    float seam = 1.0 - smoothstep(0.006, 0.02, min(fract(p.z), 1.0-fract(p.z)));
    float tiles = (n.y > 0.5) ? 1.0 - 0.35 * seam : 1.0 - 0.22 * seam;
    vec3 material = vec3(0.36, 0.35, 0.33) * tiles;
    float fixture = step(2.99,p.y) * (1.0-step(0.22,abs(p.x))) * (1.0-step(0.25,abs(p.z-section)));
    float fog = exp(-0.025 * distance(p, vec3(pc.camera.y,1.65,pc.camera.z)));
    color = vec4(mix(vec3(0.012, 0.014, 0.02), material * illumination + fixture * vec3(0.9,0.78,0.58), fog), 1.0);
}
