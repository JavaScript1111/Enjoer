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
    float aa = max(fwidth(margin) * 1.5, 0.0002);
    return 1.0 - smoothstep(-aa, aa, margin);
}
float visible(vec3 point, vec3 lamp) {
    if (pc.extra.y < 0.5)
        return box_shadow(point,lamp,vec3(0.65,0,10),vec3(1.25,2.2,10.7));
    return min(box_shadow(point,lamp,vec3(2.5,0,5.8),vec3(3.6,2.2,7.0)),
               box_shadow(point,lamp,vec3(-2.7,0.75,3.4),vec3(-0.7,0.9,4.8)));
}
float light_from(vec3 p, vec3 n, float z) {
    vec3 lamp = vec3(0.0, 2.85, z), delta = lamp - p;
    float distance_to_light = length(delta), d2 = max(dot(delta,delta), 0.01);
    float diffuse = max(dot(n, normalize(delta)), 0.0);
    float shade = 0.0;
    for (int i = 0; i < 4; ++i)
        for (int j = 0; j < 4; ++j)
            shade += visible(p+n*0.02, lamp+vec3((float(i)-1.5)*0.19,0,(float(j)-1.5)*0.19));
    float fade = 1.0 - smoothstep(5.5, 7.5, distance_to_light);
    return 7.0 * diffuse * (shade / 16.0) * fade / (1.0+d2);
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
    float section = floor(p.z / 6.0) * 6.0 + 3.0;
    float illumination = 0.11 + light_from(p,n,section) + light_from(p,n,section+6.0) + light_from(p,n,section-6.0);
    vec2 uv = abs(n.y) > 0.5 ? p.xz : vec2(p.z+p.x,p.y);
    float dirt = noise2(uv*2.5)*0.16 + noise2(uv*7.0)*0.06;
    float seam = 1.0 - smoothstep(0.006, 0.02, min(fract(p.z), 1.0-fract(p.z)));
    vec3 material = vec3(0.36,0.35,0.33) * (1.0-dirt-0.20*seam);
    if (pc.extra.y < 0.5 && p.z > 47.97 && abs(p.x) < 0.8 && p.y < 2.4) {
        material = vec3(0.25,0.16,0.10) * (0.75 + 0.25*noise2(p.xy*5));
        if (abs(p.x-0.55) < 0.04 && abs(p.y-1.0) < 0.06) material = vec3(0.7,0.65,0.5);
    }
    if (pc.extra.y < 0.5 && p.z > 47.85 && p.z < 47.97 &&
        p.x > 0.47 && p.x < 0.59 && p.y > 0.93 && p.y < 1.05)
        material = vec3(0.7,0.65,0.5);
    if (pc.extra.y > 0.5 && ((p.x > 2.49 && p.x < 3.61 && p.z > 5.79 && p.z < 7.01 && p.y < 2.21) ||
        (p.x > -2.71 && p.x < -0.69 && p.z > 3.39 && p.z < 4.81 && p.y < 0.91)))
        material = vec3(0.25,0.18,0.12) * (0.6 + 0.4*noise2(uv*4));
    float fixture = step(2.99,p.y) * (1.0-step(0.22,abs(p.x))) * (1.0-step(0.25,abs(p.z-section)));
    float fog = exp(-0.025 * distance(p, vec3(pc.camera.y,1.65,pc.camera.z)));
    color = vec4(mix(vec3(0.012,0.014,0.02), material*illumination + fixture*vec3(0.9,0.78,0.58), fog), 1.0);
}
