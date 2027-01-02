#version 460

// Far off it is a speck. Near by it is a crumb: not quite round, and no two of them alike.

layout(location = 0) in vec3 colour;
layout(location = 1) in float round_;
layout(location = 2) flat in float who;
layout(location = 0) out vec4 shown;

void main()
{
    vec2 p = gl_PointCoord * 2.0 - 1.0;
    float a = atan(p.y, p.x) + 6.28 * who;
    float edge = 0.84 + 0.10 * sin(2.0 * a + 9.0 * who) + 0.06 * sin(5.0 * a + 31.0 * who);
    float off = length(p) / edge;
    if (off > 1.0 && round_ > 0.0)
        discard;
    vec3 normal = vec3(p.x, -p.y, sqrt(max(1.0 - off * off, 0.0)));
    float lit = 0.50 + 0.72 * max(dot(normal, normalize(vec3(0.45, 0.75, 0.50))), 0.0);
    shown = vec4(pow(max(colour * mix(1.0, lit, round_), 0.0), vec3(2.2)), 1.0);
}
