#version 460

layout(location = 0) in vec3 in_color;
layout(location = 1) in vec2 in_uv;

layout(location = 0) out vec4 out_color;

/** A clear thread with a soft edge, exactly one pixel of it, and a little light around it. */
void main()
{
    float away = length(in_uv);
    float pixel = fwidth(away);
    float thread = 1.0 - smoothstep(0.4 - pixel, 0.4 + pixel, away);
    float glow = pow(max(1.0 - away, 0.0), 2.5);
    out_color = vec4(in_color * (thread + 0.4 * glow), 1.0);
}
