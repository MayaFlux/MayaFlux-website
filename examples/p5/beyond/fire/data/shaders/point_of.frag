#version 460

// Near by it is a crumb, not quite round. Far off it is a speck.

layout(location = 0) in vec4 colour;
layout(location = 1) in float round_;
layout(location = 2) flat in float who;
layout(location = 0) out vec4 shown;

void main()
{
    vec2 p = gl_PointCoord * 2.0 - 1.0;
    float a = atan(p.y, p.x + 1e-4) + 6.28 * who;
    float off = length(p) / (0.86 + 0.10 * sin(2.0 * a + 9.0 * who) + 0.04 * sin(5.0 * a + 31.0 * who));
    if (off > 1.0 && round_ > 0.0)
        discard;
    vec3 normal = vec3(p.x, -p.y, sqrt(max(1.0 - off * off, 0.0)));
    float lit = colour.a > 0.5 ? 0.55 + 0.75 * max(dot(normal, normalize(vec3(-0.35, 0.85, 0.35))), 0.0) : 1.35 - 0.8 * off;
    shown = vec4(colour.rgb * mix(1.0, lit, round_), colour.a);
}
