#version 460
#extension GL_GOOGLE_include_directive : enable
#include "include/studio.glsl"

// Every stone once more, laid flat on the floor along the light. What it lets through is its colour.

layout(location = 0) in vec3 corner;
layout(location = 2) in float body;
layout(location = 4) in vec3 normal;
layout(location = 0) out vec3 lets_through;

void main()
{
    uint n = uint(body + 0.5);
    vec4 place = places[2u * n];
    vec4 turned = places[2u * n + 1u];
    vec3 p = place.xyz + turn(turned, corner) * place.w;
    p -= SUN * max(p.y, 0.0) / SUN.y;
    p.y = 0.0;
    float facing = dot(turn(turned, normal), SUN);
    bool there = place.w > 0.0 && facing > 0.0;
    gl_Position = there ? projection * view * vec4(p, 1.0) : vec4(2.0, 2.0, 2.0, 1.0);
    float faint = exp(-0.55 * max(place.y, 0.0));
    lets_through = mix(vec3(1.0), exp(-takes(cuts[n].z) * place.w * (cuts[n].z != cuts[max(n, 1u) - 1u].z ? 0.42 : 0.9)) * 0.90, 0.85 * faint);
}
