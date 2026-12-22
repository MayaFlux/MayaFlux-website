#version 460

#include "include/lighting_influence.glsl"

layout(location = 2) in vec3 in_placed_pos;
layout(location = 3) in vec4 in_seen;
layout(location = 8) flat in vec4 in_eye;

layout(set = 0, binding = 1) uniform sampler2D warm_shade;
layout(set = 0, binding = 2) uniform sampler2D cool_shade;
layout(set = 0, binding = 3) uniform sampler2D haze;

layout(location = 0) out vec4 out_color;

const vec2 WALL = vec2(10.667, 6.0);
const vec3 PAPER = vec3(0.74, 0.71, 0.66);
const float TALL = 10.0;
const float THROUGH = 0.04;
const float SOFT = 1.3;
const float STAIN = 0.16;

const float GAIN = 2.9;
const float DEEP = 0.58;

vec4 held(uint place, vec2 across)
{
    vec2 uv = vec2(across.x, -across.y) / (2.0 * WALL) + 0.5;
    return place == 0u ? textureLod(warm_shade, uv, 0.0) : textureLod(cool_shade, uv, 0.0);
}

/** How much of a point of the wall is covered from a function, and by what colour. */
vec4 covering(uint place, vec2 at)
{
    vec2 step_at = SOFT * 2.0 * WALL / vec2(textureSize(warm_shade, 0));
    vec4 sum = vec4(0.0);
    const vec2 taps[5] = vec2[5](
        vec2(0.0), vec2(1.0, 0.4), vec2(-0.4, 1.0), vec2(-1.0, -0.4), vec2(0.4, -1.0));
    for (int i = 0; i < 5; ++i) {
        vec4 tap = held(place, at + taps[i] * step_at);
        float on = smoothstep(0.0, 0.02, tap.a);
        sum += vec4(tap.rgb * on, on);
    }
    return sum / 5.0;
}

void main()
{
    SurfaceResponse surface = SurfaceResponse(PAPER, 0.95, 0.0, 0.0, 0.04);
    InfluenceListRef list = InfluenceListRef(influence_list_address);
    vec3 facing = vec3(0.0, 0.0, 1.0);
    vec3 view = normalize(in_eye.xyz - in_placed_pos * in_eye.w);
    LobeFit plain = LobeFit(false, mat3(1.0), vec2(0.0));
    vec3 total = vec3(0.0);
    for (uint place = 0u; place < 2u; ++place) {
        Light light = influence_as_light(list.records[place]);
        vec3 reached = light_contribution(light, surface, in_placed_pos, facing, view, 1.0, plain);
        total += reached * mix(1.0, THROUGH, covering(place, in_placed_pos.xy).a);
    }
    vec3 shown = surface_lit_color(total);

    vec2 screen = in_seen.xy / in_seen.w * vec2(0.5, -0.5) + 0.5;
    vec2 texel = 1.0 / vec2(textureSize(haze, 0));
    vec2 dark = 0.25
        * (texture(haze, screen + texel * vec2(0.75, 0.25)).rg
            + texture(haze, screen + texel * vec2(-0.25, 0.75)).rg
            + texture(haze, screen + texel * vec2(-0.75, -0.25)).rg
            + texture(haze, screen + texel * vec2(0.25, -0.75)).rg);

    for (uint place = 0u; place < 2u; ++place) {
        vec4 stain = covering(place, in_placed_pos.xy);
        shown += STAIN * stain.rgb;
        float shaft = min(1.0, GAIN * dark[place]);
        vec3 left = list.records[1u - place].color;
        shown *= mix(vec3(1.0), 0.6 * left, DEEP * shaft);
    }
    out_color = vec4(shown, 1.0);
}
