#version 460

layout(location = 0) in vec3 in_position;

layout(set = 0, binding = 0) uniform RenderTransformBlock {
    mat4 view;
    mat4 projection;
    mat4 geometry;
} transform;

layout(location = 0) out vec3 out_place;

void main()
{
    out_place = in_position;
    gl_Position = transform.projection * transform.view * vec4(in_position, 1.0);
}
