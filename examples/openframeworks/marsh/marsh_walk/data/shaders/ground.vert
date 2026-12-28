#version 460
#extension GL_GOOGLE_include_directive : require
#include "marsh.glsl"

layout(location = 0) in vec3 in_position;

layout(location = 0) out vec3 out_place;

void main()
{
    out_place = in_position;
    gl_Position = transform.projection * transform.view * vec4(in_position, 1.0);
}
