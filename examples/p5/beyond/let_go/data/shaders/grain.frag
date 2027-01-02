#version 460

// Far off it is a speck. Near by it is round, and has a light side and a dark one.

layout(location = 0) in vec3 colour;
layout(location = 1) in float round_;
layout(location = 0) out vec4 shown;

void main()
{
    vec2 p = gl_PointCoord * 2.0 - 1.0;
    float off = dot(p, p);
    if (off > 1.0 && round_ > 0.0)
        discard;
    vec3 normal = vec3(p.x, -p.y, sqrt(max(1.0 - off, 0.0)));
    float lit = 0.50 + 0.72 * max(dot(normal, normalize(vec3(0.45, 0.75, 0.50))), 0.0);
    shown = vec4(pow(colour * mix(1.0, lit, round_), vec3(2.2)), 1.0);
}
