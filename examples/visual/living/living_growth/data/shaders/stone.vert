#version 460

layout(location = 0) in vec3 in_position;
layout(location = 4) in vec3 in_normal;

layout(set = 0, binding = 0) uniform RenderTransformBlock {
    mat4 view;
    mat4 projection;
    mat4 geometry;
} pc;

layout(location = 0) out vec3 out_position;
layout(location = 1) out vec3 out_normal;
layout(location = 2) flat out vec3 out_eye;

void main()
{
    gl_Position = pc.projection * pc.view * pc.geometry * vec4(in_position, 1.0);
    out_position = in_position;
    out_normal = in_normal;
    vec4 eye = inverse(pc.view * pc.geometry) * vec4(0.0, 0.0, 0.0, 1.0);
    out_eye = eye.xyz / eye.w;
}
