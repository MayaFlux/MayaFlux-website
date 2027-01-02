#version 460
#extension GL_GOOGLE_include_directive : enable
#include "include/studio.glsl"

layout(location = 0) in vec2 at;
layout(location = 0) out vec4 colour;

void main()
{
    vec4 far = inverse(projection * view) * vec4(at, 0.5, 1.0);
    vec3 from = eye();
    colour = vec4(walls(from, normalize(far.xyz / far.w - from)), 1.0);
}
