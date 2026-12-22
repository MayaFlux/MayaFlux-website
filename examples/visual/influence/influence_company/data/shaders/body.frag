#version 460

#include "include/lighting_influence.glsl"
#include "include/noise.glsl"
#include "include/simplex.glsl"

layout(location = 0) in vec3 in_color;
layout(location = 1) in vec2 in_uv;
layout(location = 2) in vec3 in_placed_pos;
layout(location = 7) in vec3 in_normal;
layout(location = 8) flat in vec4 in_eye;

layout(location = 0) out vec4 out_color;

/** What a body is made of before anyone reaches it: its own, and no two alike. */
struct Stuff {
    vec3 albedo;
    float roughness;
    float metallic;
    vec3 own;
    float height;
};

/** Three are a single living colour, three are grown through with noise. */
Stuff stuff_of(int kind, vec3 at, float grazing)
{
    float out_along = smoothstep(0.55, 2.0, length(at));
    float rim = pow(grazing, 2.0);

    if (kind == 0) {
        vec3 albedo = mix(vec3(0.55, 0.09, 0.05), vec3(0.95, 0.38, 0.18), out_along);
        return Stuff(albedo, 0.55, 0.0, albedo * 0.07 + vec3(1.0, 0.45, 0.25) * rim * 0.25, 0.0);
    }
    if (kind == 1) {
        float patches = fbm(at * 3.2, 5, 2.1, 0.55);
        float crust = turbulence(at * 9.0, 4);
        float dry = smoothstep(0.3, 0.7, crust);
        vec3 ground = mix(vec3(0.42, 0.24, 0.06), vec3(0.72, 0.52, 0.14), dry);
        float green = smoothstep(0.25, 0.6, crust);
        vec3 lichen = mix(vec3(0.12, 0.3, 0.14), vec3(0.55, 0.68, 0.38), green);
        float grown = smoothstep(-0.05, 0.12, patches - 0.06);
        vec3 albedo = mix(ground, lichen, grown);
        return Stuff(albedo, 0.8, 0.0, albedo * 0.08, 0.05 * grown + 0.025 * crust);
    }
    if (kind == 2) {
        vec3 albedo = mix(vec3(0.2, 0.02, 0.18), vec3(0.62, 0.1, 0.38), out_along);
        return Stuff(albedo, 0.85, 0.0, albedo * 0.08 + vec3(0.9, 0.3, 0.8) * rim * 0.35, 0.0);
    }
    if (kind == 3) {
        vec3 warp = vec3(fbm(at * 2.0), fbm(at * 2.0 + 7.3), fbm(at * 2.0 + 13.1));
        float vein = 1.0 - smoothstep(0.0, 0.16, abs(sin(at.y * 5.0 + 9.0 * dot(warp, vec3(0.6)))));
        vec3 stone = mix(vec3(0.015, 0.2, 0.22), vec3(0.08, 0.55, 0.52), 0.5 + 0.9 * warp.x);
        vec3 albedo = mix(stone, vec3(0.93, 0.62, 0.3), vein);
        float relief = 0.02 * vein + 0.008 * warp.y;
        return Stuff(albedo, mix(0.32, 0.22, vein), 0.75 * vein, stone * 0.07, relief);
    }
    if (kind == 4) {
        vec3 albedo = mix(vec3(0.05, 0.2, 0.05), vec3(0.4, 0.62, 0.08), out_along);
        vec3 glow = vec3(0.6, 1.0, 0.2) * out_along * out_along * 0.2;
        return Stuff(albedo, 0.4, 0.0, albedo * 0.09 + glow, 0.0);
    }
    vec3 slope;
    float speck = psrdnoise(at * 11.0, vec3(0.0), 0.0, slope);
    float rings = 0.5 + 0.5 * sin(length(at) * 38.0 + 6.0 * fbm(at * 2.6));
    vec3 albedo = mix(vec3(0.86, 0.74, 0.56), vec3(0.3, 0.14, 0.07), smoothstep(0.45, 0.85, rings));
    albedo = mix(albedo, vec3(0.08, 0.05, 0.1), smoothstep(0.35, 0.7, speck));
    return Stuff(albedo, 0.6, 0.0, albedo * 0.07, 0.022 * rings + 0.012 * speck);
}

/** A normal tilted by a height drawn on the surface, whichever way the body has turned. */
vec3 bumped(vec3 at, vec3 normal, float height)
{
    vec3 across = dFdx(at);
    vec3 down = dFdy(at);
    vec3 r1 = cross(down, normal);
    vec3 r2 = cross(normal, across);
    float det = dot(across, r1);
    vec3 tilt = sign(det) * (dFdx(height) * r1 + dFdy(height) * r2);
    vec3 result = abs(det) * normal - tilt;
    return dot(result, result) > 1e-20 ? normalize(result) : normal;
}

void main()
{
    vec3 toward = normalize(in_eye.xyz - in_placed_pos * in_eye.w);
    vec3 normal = normalize(dot(in_normal, toward) < 0.0 ? -in_normal : in_normal);

    float strength[3] = float[3](0.0, 0.0, 0.0);
    vec3 from[3] = vec3[3](vec3(0.0), vec3(0.0), vec3(0.0));
    vec3 hue[3] = vec3[3](vec3(1.0), vec3(1.0), vec3(1.0));

    if (any(notEqual(influence_list_address, uvec2(0u)))) {
        InfluenceListRef list = InfluenceListRef(influence_list_address);
        for (uint i = 0u; i < list.count; ++i) {
            InfluenceRecord r = list.records[i];
            if (r.shape == 1u || r.intensity <= 0.0) {
                continue;
            }
            for (int k = 0; k < 3; ++k) {
                if (r.intensity > strength[k]) {
                    for (int m = 2; m > k; --m) {
                        strength[m] = strength[m - 1];
                        from[m] = from[m - 1];
                        hue[m] = hue[m - 1];
                    }
                    strength[k] = r.intensity;
                    from[k] = r.position;
                    hue[k] = r.color;
                    break;
                }
            }
        }
    }

    float two = smoothstep(0.25, 1.1, strength[1]);
    float three = smoothstep(0.25, 1.1, strength[2]);

    float da = length(in_placed_pos - from[0]);
    float db = length(in_placed_pos - from[1]);
    float pair = fract(dot(hue[0] + hue[1], vec3(1.31, 2.17, 0.73)));
    float cell;
    if (pair < 0.34) {
        cell = smoothstep(-0.25, 0.25, sin(120.0 * da) + sin(120.0 * db));
    } else if (pair < 0.67) {
        cell = smoothstep(-0.2, 0.2, sin(70.0 * (da - db)) + 0.3 * sin(25.0 * (da + db)));
    } else {
        cell = smoothstep(0.15, 0.55, sin(75.0 * da) * sin(75.0 * db));
    }
    vec3 weave = mix(hue[0] * 1.15, hue[1] * 0.12, cell);
    float grazing = 1.0 - max(dot(normal, toward), 0.0);
    float shaded = in_uv.y;
    Stuff made = stuff_of(int(in_uv.x + 0.5), in_color, grazing);
    normal = bumped(in_placed_pos, normal, made.height);
    vec3 albedo = made.albedo * shaded;
    vec3 base = mix(albedo, (albedo * 1.4 + 0.12 * shaded) * weave, two);

    vec3 turns = grazing * 1.4 + vec3(0.0, 0.33, 0.67);
    vec3 film = 0.5 + 0.5 * cos(6.2831853 * turns + 18.0 * in_placed_pos.y);

    SurfaceResponse surface = SurfaceResponse(base,
        mix(made.roughness, 0.22, three), mix(made.metallic, 0.85, three), 0.0, 0.04);
    out_color = vec4(influence_shade_surface(surface, in_placed_pos, normal, in_eye,
                         made.own * shaded + three * 0.2 * film * shaded, 1.0),
        1.0);
}
