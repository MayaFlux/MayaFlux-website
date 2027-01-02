#version 460
#extension GL_GOOGLE_include_directive : enable

// One seed in flight. It glows as long as it is hot, and then it is ash.

layout(set = 0, binding = 0) uniform View { mat4 view; mat4 projection; mat4 geometry; };
layout(set = 1, binding = 0, std430) readonly buffer Told { vec4 told[]; };
layout(set = 1, binding = 1, std430) readonly buffer Burning { vec4 burning[]; };
layout(set = 1, binding = 2, std430) readonly buffer From { float from[]; };
layout(location = 0) out vec4 colour;
layout(location = 1) out float round_;
layout(location = 2) flat out float who;
#include "include/air.glsl"
#include "include/ground.glsl"

/** How much of something you still see through the smoke, and whether the rope is in front of it. */
float through(vec3 p)
{
    vec3 to = told[2].xyz - p;
    float far = length(to);
    float seen = 1.0;
    float step_ = min(far, 2.6) / 30.0;
    for (int n = 1; n <= 30; ++n) {
        vec3 q = p + to / far * step_ * (float(n) + 0.5);
        if (any(greaterThan(abs(q.xz), vec2(0.99))) || q.y > 2.98)
            continue;
        vec4 is = burning[at(ivec3((q - LOWEST) / CELL))];
        if (is.z > 0.42)
            return 0.0;
        seen *= exp(-(is.y * 3.5 + is.x * 0.8) * step_);
    }
    return seen;
}

void main()
{
    uint b = gl_VertexIndex * 18u;
    vec3 p = vec3(from[b], from[b + 1u], from[b + 2u]);
    float glows = from[b + 3u];
    gl_Position = vec4(2.0, 2.0, 2.0, 1.0);
    gl_PointSize = 1.0;
    colour = vec4(0.0);
    round_ = 0.0;
    who = chance(uint(gl_VertexIndex) * 3u);
    if (glows < 0.0)
        return;
    float seen = through(p);
    vec4 is = view * vec4(p, 1.0);
    gl_Position = projection * is;
    float size = mix(0.0016, 0.0042, who * who) * abs(projection[1][1]) * 0.5 * told[2].w / max(-is.z, 0.05);
    gl_PointSize = clamp(size, 1.3, 14.0);
    float dim = min(size / 1.3, 1.0);
    vec3 hot = mix(vec3(1.0, 0.16, 0.02), vec3(1.0, 0.62, 0.20), smoothstep(0.25, 0.9, glows));
    vec3 lit = vec3(0.16, 0.13, 0.11) * burning[at(ivec3((clamp(p, vec3(-0.97, 0.02, -0.97), vec3(0.97, 2.9, 0.97)) - LOWEST) / CELL))].w;
    colour = vec4((hot * 1.9 * smoothstep(0.04, 0.7, glows) + lit * 0.6) * seen * dim, 0.0);
    round_ = smoothstep(3.0, 6.0, gl_PointSize);
}
