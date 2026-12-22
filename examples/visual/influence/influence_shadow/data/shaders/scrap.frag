#version 460

#include "include/lighting_influence.glsl"

layout(location = 1) in vec2 in_uv;
layout(location = 2) in vec3 in_placed_pos;
layout(location = 7) in vec3 in_normal;
layout(location = 8) flat in vec4 in_eye;

layout(set = 0, binding = 1) uniform sampler2D diffuseTex;

layout(location = 0) out vec4 out_color;

const float GLOW = 0.3;

void main()
{
    vec3 normal = normalize(in_normal);
    vec3 view = normalize(in_eye.xyz - in_placed_pos * in_eye.w);
    normal = dot(normal, view) < 0.0 ? -normal : normal;

    vec3 base = texture(diffuseTex, in_uv).rgb;
    SurfaceResponse surface = SurfaceResponse(base, 0.8, 0.0, 0.0, 0.04);
    vec3 lit = influence_shade_surface(surface, in_placed_pos, normal, in_eye, GLOW * base, 1.0);
    out_color = vec4(lit, 1.0);
}
