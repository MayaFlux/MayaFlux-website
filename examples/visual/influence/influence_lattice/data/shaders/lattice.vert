#version 460

#include "include/lighting_influence.glsl"
#include "include/view_eye.glsl"
#include "rise.glsl"

layout(location = 0) in vec3 in_position;
layout(location = 3) in vec2 in_uv;

layout(set = 0, binding = 0) uniform RenderTransformBlock {
    mat4 view;
    mat4 projection;
    mat4 geometry;
} transform;

layout(set = 0, binding = 1) uniform sampler2D diffuseTex;

layout(location = 2) out vec3 out_placed_pos;
layout(location = 8) flat out vec4 out_eye;

void main()
{
    vec4 placed = transform.geometry * vec4(in_position, 1.0);
    placed.y += rise(diffuseTex, placed.xz);
    gl_Position = transform.projection * transform.view * placed;
    out_placed_pos = placed.xyz;
    out_eye = view_eye(transform.view, transform.projection);
}
