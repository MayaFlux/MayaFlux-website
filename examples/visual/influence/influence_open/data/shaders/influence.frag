#version 460

#include "include/lighting_influence.glsl"

layout(location = 0) in vec2 fragTexCoord;
layout(location = 1) in vec3 in_placed_pos;
layout(location = 8) flat in vec4 in_eye;

layout(set = 0, binding = 1) uniform sampler2D picture;

layout(location = 0) out vec4 out_color;

const float RELIEF = 3.0;
const float BULGE = 0.25;
const float DEPTH = 0.04;

vec3 colour_at(vec2 uv)
{
    return surface_texture_color(texture(picture, 1.0 - abs(1.0 - mod(uv, 2.0))).rgb);
}

float height_at(vec2 uv)
{
    return dot(colour_at(uv), vec3(0.299, 0.587, 0.114));
}

void main()
{
    vec2 toward = position.xy - in_placed_pos.xy;
    float near = pow(clamp(1.0 - length(toward) / radius, 0.0, 1.0), 2.0);

    vec2 uv = fragTexCoord + vec2(toward.x, -toward.y) * near * size * BULGE;
    uv -= vec2(position.x, -position.y) * height_at(uv) * extent.x * DEPTH;

    vec2 texel = 1.0 / vec2(textureSize(picture, 0));
    vec2 slope = vec2(
        height_at(uv + vec2(texel.x, 0.0)) - height_at(uv - vec2(texel.x, 0.0)),
        height_at(uv + vec2(0.0, texel.y)) - height_at(uv - vec2(0.0, texel.y)));
    vec3 normal = normalize(vec3(-slope.x * RELIEF, slope.y * RELIEF, 1.0));

    vec3 tint = mix(vec3(1.0), color / max(max(color.r, color.g), color.b), near);
    vec3 base = colour_at(uv) * tint;

    vec3 shown = intensity > 0.0
        ? influence_shade(base, in_placed_pos, normal, in_eye)
        : surface_lit_color(base);
    out_color = vec4(shown, 1.0);
}
