#version 460

layout(location = 0) in vec3 in_position;

layout(set = 0, binding = 0) uniform RenderTransformBlock {
    mat4 view;
    mat4 projection;
    mat4 geometry;
} pc;

#include "include/view_eye.glsl"

layout(location = 2) out vec3 out_placed_pos;
layout(location = 3) out vec4 out_seen;
layout(location = 8) flat out vec4 out_eye;

void main()
{
    gl_Position = pc.projection * pc.view * vec4(in_position, 1.0);
    out_placed_pos = in_position;
    out_seen = gl_Position;
    out_eye = view_eye(pc.view, pc.projection);
}
