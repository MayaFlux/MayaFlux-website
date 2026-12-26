#version 460
layout(location = 1) in vec2 in_uv;
layout(location = 2) in float in_read;
layout(location = 7) in vec3 in_normal;

/** The face's panel as Forma draws it. */
layout(set = 0, binding = 1) uniform sampler2D paper;

layout(location = 0) out vec4 out_color;

/** What the reading line is on lights up, the paint most and the bare sheet faintly. */
void main()
{
    vec3 lamp = normalize(vec3(-0.35, 0.45, 0.85));
    float lit = 0.35 + 0.75 * abs(dot(normalize(in_normal), lamp));
    vec3 colour = texture(paper, in_uv).rgb;

    vec2 cell = abs(fract(in_uv * vec2(16.0, 12.0)) - 0.5);
    colour += 0.012 * smoothstep(0.47, 0.5, max(cell.x, cell.y));
    colour *= lit + 2.2 * in_read;
    out_color = vec4(colour + 0.025 * in_read, 1.0);
}
