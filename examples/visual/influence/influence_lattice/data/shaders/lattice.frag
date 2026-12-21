#version 460

#include "include/lighting_influence.glsl"
#include "rise.glsl"

layout(location = 2) in vec3 in_placed_pos;
layout(location = 8) flat in vec4 in_eye;

layout(set = 0, binding = 1) uniform sampler2D diffuseTex;

layout(location = 0) out vec4 out_color;

const float STEP = 0.004;

void main()
{
    vec2 xz = in_placed_pos.xz;
    float along = rise(diffuseTex, xz + vec2(STEP, 0.0)) - rise(diffuseTex, xz - vec2(STEP, 0.0));
    float across = rise(diffuseTex, xz + vec2(0.0, STEP)) - rise(diffuseTex, xz - vec2(0.0, STEP));
    vec3 normal = normalize(vec3(-along, 2.0 * STEP, -across));

    vec3 stain = vec3(0.0);
    float weight = 0.0;
    if (any(notEqual(influence_list_address, uvec2(0u)))) {
        InfluenceListRef list = InfluenceListRef(influence_list_address);
        for (uint i = 0u; i < list.count; ++i) {
            InfluenceRecord r = list.records[i];
            float near = pow(clamp(1.0 - length(r.position.xz - xz) / max(r.radius, 1e-4), 0.0, 1.0), 2.0);
            stain += r.color / max(max(r.color.r, max(r.color.g, r.color.b)), 1e-4) * near;
            weight += near;
        }
    }

    vec3 base = texture(diffuseTex, clamp(uv_of(xz), 0.0, 1.0)).rgb;
    vec3 tint = mix(vec3(1.0), stain / max(weight, 1e-4), clamp(weight, 0.0, 1.0));
    out_color = vec4(influence_shade(base * tint, in_placed_pos, normal, in_eye), 1.0);
}
