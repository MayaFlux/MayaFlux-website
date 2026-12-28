#version 460

// The wall behind the cloth, which is what shines through a tear.

layout(location = 1) in vec2 in_uv;
layout(location = 2) in vec3 in_placed_pos;

layout(location = 0) out vec4 out_color;

void main()
{
    // How far this point is from the lamp, which stands up and to the right.
    vec2 from = (in_placed_pos.xy - vec2(0.9, 0.65)) * vec2(0.62, 0.85);
    float near = exp(-1.5 * dot(from, from));

    // Warm round the lamp, falling off into a dark blue.
    vec3 c = vec3(1.0, 0.50, 0.18) * (0.85 * near + 0.5 * near * near)
        + vec3(0.012, 0.014, 0.022);

    // The same roll off as on the threads.
    c = c * (2.51 * c + 0.03) / (c * (2.43 * c + 0.59) + 0.14);

    out_color = vec4(c, 1.0);
}
