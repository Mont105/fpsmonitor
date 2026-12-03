#version 450
layout(push_constant) uniform P {
    vec2 fb;
    vec2 origen;
    float escala;
    uint srgb;
    uint w;
    uint h;
} p;

void main() {
    vec2 c = vec2(float(gl_VertexIndex & 1), float(gl_VertexIndex >> 1));
    vec2 px = p.origen + c * vec2(float(p.w), float(p.h)) * p.escala;
    gl_Position = vec4(px / p.fb * 2.0 - 1.0, 0.0, 1.0);
}
