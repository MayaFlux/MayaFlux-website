#version 460

layout(location = 0) in vec4 in_color;
layout(location = 1) in vec2 in_uv;
layout(location = 2) in vec3 in_normal;
layout(location = 3) in vec4 in_tangent;
layout(location = 4) flat in uint in_held;

layout(location = 0) out vec4 out_colour;

const float RING_INNER = 0.62;
const float RING_OUTER = 0.9;
const float EDGE_DIM = 0.35;

/** @brief A wrist ring, or a soft round dot of a trail or a spark. */
void main()
{
    const float d = length((gl_PointCoord - 0.5) * 2.0);
    if (in_uv.x > 0.5) {
        if (d < RING_INNER || d > RING_OUTER) {
            discard;
        }
        out_colour = vec4(in_color.rgb, 1.0);
        return;
    }
    if (d > 1.0) {
        discard;
    }
    out_colour = vec4(in_color.rgb * (1.0 - EDGE_DIM * d), 1.0);
}
