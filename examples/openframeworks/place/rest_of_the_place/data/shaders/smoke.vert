#version 460

layout(location = 0) in vec3 in_position;
layout(location = 1) in vec4 in_color;
layout(location = 2) in float in_scalar;
layout(location = 3) in vec2 in_uv;
layout(location = 4) in vec3 in_normal;
layout(location = 5) in vec4 in_tangent;
layout(location = 6) in uint in_group;

layout(location = 0) out vec4 out_color;
layout(location = 1) out vec2 out_uv;
layout(location = 2) out vec3 out_normal;
layout(location = 3) out vec4 out_tangent;
layout(location = 4) flat out uint out_held;

const float LARGEST_SPRITE = 512.0;

/** @brief A facet as a point sprite at the place the grid gave it, as big as its size says. */
void main()
{
    gl_Position = vec4(in_position.xy, 0.0, 1.0);
    gl_PointSize = clamp(in_scalar, 1.0, LARGEST_SPRITE);
    out_color = in_color;
    out_uv = in_uv;
    out_normal = in_normal;
    out_tangent = in_tangent;
    out_held = in_group;
}
