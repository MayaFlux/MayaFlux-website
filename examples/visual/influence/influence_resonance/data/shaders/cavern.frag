#version 460

#include "include/lighting_influence.glsl"

layout(location = 2) in vec3 in_placed_pos;
layout(location = 7) in vec3 in_normal;
layout(location = 8) flat in vec4 in_eye;

layout(set = 0, binding = 1) uniform sampler2D diffuseTex;

layout(location = 0) out vec4 out_color;

const float SCALE = 0.8;
const float SHARP = 4.0;
const float CLEAR = 2.0;
const float GONE = 3.0;

vec3 triplanar(vec3 p, vec3 n)
{
    vec3 w = pow(abs(n), vec3(SHARP));
    w /= w.x + w.y + w.z;
    return texture(diffuseTex, p.zy * SCALE).rgb * w.x
        + texture(diffuseTex, p.xz * SCALE).rgb * w.y
        + texture(diffuseTex, p.xy * SCALE).rgb * w.z;
}

void main()
{
    vec3 normal = normalize(in_normal);
    vec3 view = normalize(in_eye.xyz - in_placed_pos * in_eye.w);
    normal = dot(normal, view) < 0.0 ? -normal : normal;

    vec3 lit = influence_shade(triplanar(in_placed_pos, normal), in_placed_pos, normal, in_eye);
    float seen = 1.0 - smoothstep(CLEAR, GONE, distance(in_placed_pos, in_eye.xyz));
    out_color = vec4(seen * lit, 1.0);
}
