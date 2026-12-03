#version 450
layout(push_constant) uniform P {
    vec2 fb;
    vec2 origen;
    float escala;
    uint srgb;
    uint w;
    uint h;
} p;

layout(set = 0, binding = 0) readonly buffer B { uint d[]; } b;
layout(location = 0) out vec4 o;

const vec3 PAL[8] = vec3[8](
    vec3(0.92, 0.92, 0.92),
    vec3(0.55, 0.91, 0.63),
    vec3(1.00, 0.72, 0.42),
    vec3(1.00, 0.33, 0.33),
    vec3(0.53, 0.53, 0.58),
    vec3(0.55, 0.80, 0.98),
    vec3(0.80, 0.65, 1.00),
    vec3(1.00, 1.00, 1.00)
);

void main() {
    vec2 q = (gl_FragCoord.xy - p.origen) / p.escala;
    uint x = min(uint(max(q.x, 0.0)), p.w - 1u);
    uint y = min(uint(max(q.y, 0.0)), p.h - 1u);
    uint i = y * p.w + x;
    uint v = (b.d[i >> 2] >> ((i & 3u) * 8u)) & 0xffu;
    if (v == 0u) discard;
    vec4 col = (v == 1u) ? vec4(0.03, 0.03, 0.05, 0.62) : vec4(PAL[(v - 2u) & 7u], 1.0);
    if (p.srgb != 0u) col.rgb = pow(col.rgb, vec3(2.2));
    o = col;
}
