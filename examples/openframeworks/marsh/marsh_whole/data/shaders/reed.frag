#version 460
#extension GL_GOOGLE_include_directive : require
#include "marsh.glsl"

layout(location = 0) in vec3 in_place;
layout(location = 1) in vec3 in_light;
layout(location = 0) out vec4 out_color;

void main()
{
    out_color = seen(in_light, distance(eye(), in_place));
}
