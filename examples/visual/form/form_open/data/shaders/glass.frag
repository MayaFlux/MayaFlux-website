#version 460

layout(location = 0) in vec3 in_color;
layout(location = 1) in vec2 in_uv;
layout(location = 2) in vec3 in_normal;
layout(location = 3) in vec3 in_placed_pos;
layout(location = 5) flat in float in_scalar;
layout(location = 8) flat in vec4 in_eye;

layout(location = 0) out vec4 out_color;

const vec3 KEY_LIGHT = normalize(vec3(0.4, 0.8, 0.5));
const float RIM_SHARPNESS = 2.0;
const float BASE_SHADE = 0.6;
const float AMBIENT = 0.4;
const float FACE_ALPHA = 0.25;
const float EDGE_ALPHA = 0.8;

void main()
{
    vec3 n = normalize(gl_FrontFacing ? in_normal : -in_normal);
    vec3 v = normalize(in_eye.xyz - in_placed_pos);
    float rim = pow(1.0 - abs(dot(n, v)), RIM_SHARPNESS);
    float key = 0.5 + 0.5 * dot(n, KEY_LIGHT);
    float lit = AMBIENT + (1.0 - AMBIENT) * key;
    vec3 body = in_color * in_scalar * mix(BASE_SHADE, 1.0, in_uv.y) * lit;
    out_color = vec4(body + rim * in_color, mix(FACE_ALPHA, EDGE_ALPHA, rim));
}
