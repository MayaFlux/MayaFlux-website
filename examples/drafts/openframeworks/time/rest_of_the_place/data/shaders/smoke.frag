#version 460
layout(location = 0) in vec4 in_color;
layout(location = 0) out vec4 shown;

// Each cell is a soft round spot, so that the grid does not show.
void main()
{
    vec2 off = 2.0 * gl_PointCoord - 1.0;
    float round = max(1.0 - dot(off, off), 0.0);
    float lit = clamp(0.5 + 4.0 * dot(in_color.yz, normalize(vec2(0.6, -0.8))), 0.0, 1.2);
    vec3 body = mix(vec3(0.10, 0.12, 0.22), vec3(0.80, 0.58, 0.46), lit);
    shown = vec4(body, 0.15 * round * smoothstep(0.02, 0.9, in_color.x));
}
