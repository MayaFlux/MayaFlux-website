#version 460

#include "include/lighting_influence.glsl"

layout(location = 1) in vec2 in_uv;
layout(location = 2) in vec3 in_placed_pos;

layout(location = 0) out vec4 out_color;

void main()
{
    /* The membrane stands at z = -2.4 and a height of one reaches 0.6 out of it. */
    float height = (in_placed_pos.z + 2.4) / 0.6;

    vec2 weave = abs(fract(in_uv * vec2(360.0, 225.0)) - 0.5);
    float thread = max(smoothstep(0.36, 0.49, weave.x), smoothstep(0.36, 0.49, weave.y));

    float iso = abs(fract(height * 9.0) - 0.5);
    float ring = (1.0 - smoothstep(0.0, 1.5 * fwidth(height * 9.0) + 0.02, 0.5 - iso))
        * smoothstep(0.015, 0.12, abs(height));

    vec3 reach = vec3(0.0);
    if (any(notEqual(influence_list_address, uvec2(0u)))) {
        InfluenceListRef list = InfluenceListRef(influence_list_address);
        for (uint i = 0u; i < list.count; ++i) {
            InfluenceRecord r = list.records[i];
            float away = length(r.position.xy - in_placed_pos.xy) / max(r.radius, 1e-4);
            float near = clamp(1.0 - away, 0.0, 1.0);
            reach += r.color * r.intensity * near * near * 0.4;
        }
    }

    vec3 base = vec3(0.0015, 0.0018, 0.0033) + thread * (vec3(0.004, 0.006, 0.012) + 0.14 * reach);
    out_color = vec4(base + ring * (0.06 * vec3(0.4, 0.6, 1.0) + 0.55 * reach), 1.0);
}
