#version 460

layout(location = 1) in vec2 in_uv;
layout(location = 2) in vec3 in_placed_pos;

layout(set = 0, binding = 1) uniform sampler2D diffuseTex;

layout(location = 0) out vec4 out_color;

/** Heights are kept as a share of this, above any scrap or function. */
const float TALL = 10.0;

void main()
{
    out_color = vec4(texture(diffuseTex, in_uv).rgb, clamp(in_placed_pos.z / TALL, 0.02, 1.0));
}
