#version 460
#extension GL_GOOGLE_include_directive : enable
#include "cell.glsl"

// Skin outside, as on Somebody. Inside it is raw, and runs in strings.

layout(set = 0, binding = 0) uniform View
{
    mat4 view;
    mat4 projection;
    mat4 geometry;
};
layout(set = 1, binding = 0, std430) readonly buffer Told { vec4 told; };

layout(location = 0) in vec3 place;
layout(location = 1) in vec3 facing;
layout(location = 2) in vec3 way_;
layout(location = 3) in vec3 is;
layout(location = 0) out vec4 colour;

const vec3 LAMP = normalize(vec3(-0.55, 0.65, 0.60));

void main()
{
    vec3 eye = inverse(view)[3].xyz;
    vec3 ray = place - eye;
    float away = length(ray);
    ray /= away;
    vec3 normal = normalize(facing + 1e-12);
    normal = dot(normal, ray) > 0.0 ? -normal : normal;
    vec3 way = normalize(way_);
    float knows = is.x;

    float land = lie(way, told.w);
    float f = smoothstep(0.0, 0.85, land);
    float grown = knows > 0.02 ? ornament(way, land) * knows * knows : 0.0;
    vec3 furrow = mix(vec3(0.05, 0.07, 0.10), vec3(0.16, 0.01, 0.04), knows);
    vec3 ridge = mix(
        vec3(0.30, 0.35, 0.39), mix(vec3(0.44, 0.07, 0.08), vec3(0.86, 0.50, 0.24), grown), knows);
    vec3 stuff = mix(furrow, ridge, smoothstep(0.05, 0.9, f));

    float fine = 1.0 - smoothstep(0.6, 3.0, away);
    float strings = 0.5
        + 0.5
            * sin(way.y * 130.0 + 5.0 * sin(atan(way.z, way.x) * 60.0)
                + 2.0 * sin(atan(way.z, way.x) * 211.0));
    vec3 flesh = mix(vec3(0.24, 0.006, 0.016), vec3(0.74, 0.13, 0.09), strings * strings);
    flesh = mix(flesh, vec3(0.92, 0.66, 0.46), 0.5 * pow(strings, 10.0) * fine);
    stuff = mix(stuff, flesh, is.y);

    float lit = max(dot(normal, LAMP) * 0.85 + 0.15, 0.0);
    float carried = max(dot(normal, -ray), 0.0) * 0.44 / (0.10 + away * away);
    float glance = max(dot(normal, normalize(LAMP - ray)), 0.0);
    float edge = pow(1.0 - max(dot(normal, -ray), 0.0), 3.0);
    colour.rgb = stuff * (0.06 + 0.95 * lit + carried)
        + vec3(1.0, 0.86, 0.72)
            * (pow(glance, 40.0) * (0.10 + 0.40 * knows) + 1.1 * is.y * pow(glance, 120.0))
        + vec3(0.16, 0.26, 0.42) * edge * 0.5 * (1.0 - is.y);
    colour.rgb *= exp(-0.14 * away);
    colour.a = 1.0;
}
