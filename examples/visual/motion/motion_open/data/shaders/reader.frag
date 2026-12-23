#version 460
#extension GL_GOOGLE_include_directive : enable

#include "include/layer_surface.glsl"

layout(location = 0) in vec3 in_color;
layout(location = 1) in vec2 in_uv;
layout(location = 2) in vec3 in_normal;
layout(location = 3) flat in uint in_slot;
layout(location = 5) flat in uint in_group;

layout(set = 0, binding = 14, std430) readonly buffer SlotEntries {
    uint slot_entry[];
};

layout(location = 0) out vec4 out_color;

layout(constant_id = 20) const int READER = 0;

const float BEHIND = 0.00001;
const float CUTOFF = 0.5;
const vec3 LIGHT_FROM = vec3(0.35, 0.8, 0.5);
const float AMBIENT = 0.2;
const float SKY = 0.25;
const float DIRECT = 0.85;
const float GHOST_FLOOR = 0.25;
const vec3 LUMA = vec3(0.2126, 0.7152, 0.0722);

const vec3 HUES[5] = vec3[](
    vec3(1.0),
    vec3(1.0, 0.48, 0.03),
    vec3(0.34, 0.16, 0.95),
    vec3(0.01, 0.65, 0.42),
    vec3(0.95, 0.07, 0.18));

void main()
{
    gl_FragDepth = gl_FragCoord.z + float(READER) * BEHIND;

    uint entry = in_group != 0u ? in_group - 1u : slot_entry[in_slot];
    vec4 sampled = vec4(in_color, 1.0);
    if (layer_present(entry, 0u)) {
        sampled *= layer_surface_sample(entry, 0u, in_uv, dFdx(in_uv), dFdy(in_uv));
    }
    vec3 surface = layer_surface_color(entry, sampled, CUTOFF).rgb;

    if (READER != 0) {
        float brightness = dot(surface, LUMA);
        surface = HUES[READER] * mix(GHOST_FLOOR, 1.0, brightness);
    }

    vec3 normal = normalize(in_normal);
    float facing = max(dot(normal, normalize(LIGHT_FROM)), 0.0);
    float light = AMBIENT + SKY * (0.5 + 0.5 * normal.y) + DIRECT * facing;
    out_color = vec4(surface_shown_color(surface * light), 1.0);
}
