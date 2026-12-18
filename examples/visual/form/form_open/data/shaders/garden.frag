#version 460

layout(location = 0) in vec3 in_color;
layout(location = 1) in vec2 in_uv;
layout(location = 2) in vec3 in_normal;
layout(location = 3) in vec3 in_placed_pos;
layout(location = 5) flat in float in_scalar;

layout(location = 0) out vec4 out_color;

const vec3 KEY_LIGHT = normalize(vec3(0.4, 0.8, 0.5));
const float FADE_START = 10.0;
const float FADE_END = 15.0;
const float BASE_SHADE = 0.5;
const float AMBIENT = 0.3;

void main()
{
    vec3 n = normalize(gl_FrontFacing ? in_normal : -in_normal);
    float key = 0.5 + 0.5 * dot(n, KEY_LIGHT);
    float fade = 1.0 - smoothstep(FADE_START, FADE_END, length(in_placed_pos.xz));
    float lit = AMBIENT + (1.0 - AMBIENT) * key;
    out_color = vec4(in_color * in_scalar * mix(BASE_SHADE, 1.0, in_uv.y) * lit * fade, 1.0);
}
