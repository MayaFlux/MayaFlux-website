#version 460

#include "include/lighting_influence.glsl"

layout(location = 2) in vec3 in_placed_pos;
layout(location = 8) flat in vec4 in_eye;

layout(set = 0, binding = 1) uniform sampler2D warm_shade;
layout(set = 0, binding = 2) uniform sampler2D cool_shade;

layout(location = 0) out vec4 out_color;

const vec2 WALL = vec2(10.667, 6.0);
const float TALL = 10.0;
const int STEPS = 22;
const float REACH = 5.0;

float over(uint place, vec2 across)
{
    vec2 uv = vec2(across.x, -across.y) / (2.0 * WALL) + 0.5;
    return TALL
        * (place == 0u ? textureLod(warm_shade, uv, 0.0).a : textureLod(cool_shade, uv, 0.0).a);
}

/** How much of the way from the eye to the wall lies in each function's shadow. */
void main()
{
    InfluenceListRef list = InfluenceListRef(influence_list_address);
    vec3 eye = in_eye.xyz;

    float start = clamp((eye.z - REACH) / (eye.z - in_placed_pos.z), 0.0, 1.0);
    float jitter = fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715))));
    vec2 dark = vec2(0.0);
    for (int i = 0; i < STEPS; ++i) {
        vec3 p = mix(eye, in_placed_pos, mix(start, 1.0, (float(i) + jitter) / float(STEPS)));
        for (uint place = 0u; place < 2u; ++place) {
            vec3 from = list.records[place].position;
            vec2 behind = from.xy + (p.xy - from.xy) * from.z / max(from.z - p.z, 1e-3);
            dark[place] += over(place, behind) > p.z + 0.04 && p.z < from.z ? 1.0 : 0.0;
        }
    }
    out_color = vec4(dark / float(STEPS), 0.0, 1.0);
}
