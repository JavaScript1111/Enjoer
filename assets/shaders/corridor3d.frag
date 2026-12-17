#version 450
layout(location = 0) in vec3 world_position;
layout(location = 1) in vec3 world_normal;
layout(push_constant) uniform Push { vec4 camera; vec4 extra; } pc;
layout(location = 0) out vec4 color;

float box_shadow(vec3 point, vec3 lamp, vec3 low, vec3 high) {
    vec3 inv = 1.0 / (lamp - point + vec3(0.000001));
    vec3 a = (low - point) * inv, b = (high - point) * inv;
    vec3 lo = min(a,b), hi = max(a,b);
    float enter = max(max(lo.x,lo.y),lo.z);
    float leave = min(min(hi.x,hi.y),hi.z);
    float margin = min(leave - max(enter, 0.0), min(0.999 - enter, leave - 0.001));
    float width = mix(0.015, 0.05, clamp(enter, 0.0, 1.0));
    return 1.0 - smoothstep(-width, width, margin);
}
float visible(vec3 point, vec3 lamp) {
    if (pc.extra.y < 0.5)
        return box_shadow(point,lamp,vec3(0.65,0,10),vec3(1.25,2.2,10.7));
    return min(box_shadow(point,lamp,vec3(pc.extra.z-1.05,0,7.05),vec3(pc.extra.z+1.05,2.48,8.0)),
        min(box_shadow(point,lamp,vec3(2.5,0,5.8),vec3(3.6,2.2,7.0)),
            box_shadow(point,lamp,vec3(-2.7,0.75,3.4),vec3(-0.7,0.9,4.8))));
}
float light_from(vec3 p, vec3 n, float z, float shadow_weight) {
    vec3 lamp = vec3(0.0, 2.85, z), delta = lamp - p;
    float distance_to_light = length(delta), d2 = max(dot(delta,delta), 0.01);
    float diffuse = max(dot(n, normalize(delta)), 0.0);
    if (distance_to_light >= 7.5 || diffuse <= 0.0) return 0.0;
    float shade = 1.0;
    if (shadow_weight > 0.0) shade = mix(1.0, visible(p+n*0.02, lamp), shadow_weight);
    float fade = 1.0 - smoothstep(5.5, 7.5, distance_to_light);
    return 7.0 * diffuse * shade * fade / (1.0+d2);
}
float hash21(vec2 p) { return fract(sin(dot(p,vec2(127.1,311.7))) * 43758.5453); }
float noise2(vec2 p) {
    vec2 cell = floor(p), f = fract(p);
    f = f*f*(3.0-2.0*f);
    return mix(mix(hash21(cell),hash21(cell+vec2(1,0)),f.x),
               mix(hash21(cell+vec2(0,1)),hash21(cell+vec2(1,1)),f.x),f.y);
}
void main() {
    vec3 p = world_position, n = normalize(world_normal);
    float distance_to_camera = distance(p, vec3(pc.camera.y,1.65,pc.camera.z));
    vec3 fog_color = vec3(0.012,0.014,0.02);
    if (distance_to_camera >= 95.0) { color = vec4(fog_color, 1.0); return; }
    float visibility = exp(-0.038 * distance_to_camera) * (1.0-smoothstep(60.0,95.0,distance_to_camera));
    float shadow_weight = smoothstep(0.24, 0.55, visibility);
    float section = floor(p.z / 6.0) * 6.0 + 3.0;
    float illumination = 0.11 + light_from(p,n,section,shadow_weight) +
        light_from(p,n,section+6.0,shadow_weight) + light_from(p,n,section-6.0,shadow_weight);
    vec2 uv = abs(n.y) > 0.5 ? p.xz : vec2(p.z+p.x,p.y);
    float dirt = noise2(uv*2.5)*0.16 + noise2(uv*7.0)*0.06;
    float seam = 1.0 - smoothstep(0.006, 0.02, min(fract(p.z), 1.0-fract(p.z)));
    vec3 material = vec3(0.36,0.35,0.33) * (1.0-dirt-0.20*seam);
    if (pc.extra.y < 0.5 && p.z > 47.97 && abs(p.x) < 0.8 && p.y < 2.4) {
        material = vec3(0.25,0.16,0.10) * (0.75 + 0.25*noise2(p.xy*5));
    }
    if (pc.extra.y < 0.5 && p.z >= 47.89 && p.z < 47.98 &&
        p.x > 0.47 && p.x < 0.59 && p.y > 0.93 && p.y < 1.05)
        material = vec3(0.7,0.65,0.5);
    if (pc.extra.y > 0.5 && ((p.x > 2.49 && p.x < 3.61 && p.z > 5.79 && p.z < 7.01 && p.y < 2.21) ||
        (p.x > -2.71 && p.x < -0.69 && p.z > 3.39 && p.z < 4.81 && p.y > 0.005 && p.y < 0.91)))
        material = vec3(0.25,0.18,0.12) * (0.6 + 0.4*noise2(uv*4));
    if (pc.extra.y > 0.5 && p.z >= 6.98 && p.z <= 8.001 &&
        abs(p.x-pc.extra.z) <= 1.10 && p.y < 2.51) {
        float panel = 1.0 - smoothstep(0.015, 0.035, abs(abs(p.x-pc.extra.z)-0.63));
        float grain = noise2(vec2((p.x-pc.extra.z)*5.0, p.y*1.3));
        material = vec3(0.36,0.23,0.13) * (0.65 + 0.35*grain + 0.18*panel);
        if (abs(p.x-pc.extra.z) < 0.08 && p.y > 1.04 && p.y < 1.22 && p.z < 7.05)
            material = vec3(0.65,0.52,0.29);
    }
    if (pc.extra.y > 0.5 && p.z > 21.82 && p.y > 1.09 && p.y < 1.61 &&
        abs(abs(p.x)-2.0) < 0.26) {
        bool powered = p.x < 0.0 ? pc.extra.w >= 1.0 : pc.extra.w >= 2.0;
        material = powered ? vec3(0.25,0.65,0.35) : vec3(0.65,0.18,0.12);
    }
    if (pc.extra.y > 0.5 && pc.extra.w > 1.5 && p.z > 21.82 && p.z < 21.91 && p.y < 1.13 && abs(p.x) < 2.05)
        material = vec3(0.08,0.08,0.07);
    float fixture = step(2.99,p.y) * (1.0-step(0.22,abs(p.x))) * (1.0-step(0.25,abs(p.z-section)));
    color = vec4(mix(fog_color, material*illumination + fixture*vec3(0.9,0.78,0.58), visibility), 1.0);
}
