#version 460
#extension GL_GOOGLE_include_directive : enable

// A shoot, a line of thirty six crumbs. It is lit by what still glows, and then by the morning.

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

const uint CRUMBS = 36u;

void main()
{
    uint i = gl_VertexIndex / CRUMBS;
    uint k = gl_VertexIndex % CRUMBS;
    float life = from[i * 18u];
    float tall = life * shoot(i);
    gl_Position = vec4(2.0, 2.0, 2.0, 1.0);
    gl_PointSize = 1.0;
    colour = vec4(0.0);
    round_ = 0.0;
    uint dice = gl_VertexIndex * 7u;
    who = chance(dice + 3u);
    if (life < 0.05 || tall < 0.001)
        return;

    // One shoot, from the ground up. It bends, and gets thinner.
    float up = (float(k) + 0.5) / float(CRUMBS);
    vec2 stands = place_of(ivec2(i % uint(SIDE), i / uint(SIDE)));
    stands += (vec2(chance(i * 29u), chance(i * 31u)) - 0.5) * 2.0 * REACH / float(SIDE);
    float a = 6.2831853 * chance(i * 17u);
    vec2 leans = vec2(cos(a), sin(a)) * tall * (0.25 + 0.75 * chance(i * 37u)) * up * up;
    vec3 p = vec3(stands.x + leans.x, 0.002 + tall * up * (1.0 - 0.22 * up), stands.y + leans.y);
    if (through(p + vec3(0.0, 0.004, 0.0)) < 0.02)
        return;
    vec4 is = view * vec4(p, 1.0);
    gl_Position = projection * is;
    float wide = max(tall / float(CRUMBS) * 1.7, mix(0.0017, 0.0005, up));
    gl_PointSize = clamp(min(wide, 0.0052) * abs(projection[1][1]) * 0.5 * told[2].w / max(-is.z, 0.05), 1.5, 40.0);

    // Young ones are teal, others have more yellow, and a few are as red as what they come from.
    float kind = chance(i * 41u);
    vec3 leaf = mix(vec3(0.05, 0.34, 0.24), vec3(0.26, 0.42, 0.10), smoothstep(0.35, 0.9, kind));
    leaf = mix(leaf, vec3(0.75, 0.22, 0.06), smoothstep(0.90, 0.97, kind) * smoothstep(0.3, 0.9, up));
    leaf *= mix(0.45, 1.15, up) * mix(0.55, 1.35, chance(i * 43u));
    float morning = smoothstep(0.0, 1.0, from[i * 18u + 3u]);
    vec3 to = normalize(told[2].xyz - p);
    float shines = pow(max(dot(-to, normalize(MORNING)), 0.0), 3.0); // the light comes through them
    float fire = burning[at(ivec3((clamp(p, vec3(-0.97, 0.05, -0.97), vec3(0.97)) - LOWEST) / CELL))].w;
    vec3 light = vec3(0.50, 0.68, 0.95) * (0.05 + 0.07 * morning)
        + vec3(1.0, 0.78, 0.55) * morning * (0.10 + 1.5 * shines) * smoothstep(-0.1, 0.6, up)
        + vec3(1.0, 0.42, 0.15) * (1.6 * fire + 0.9 * from[i * 18u + 2u] * (1.0 - up));
    colour = vec4(leaf * light, 1.0);
    round_ = 0.35 * smoothstep(3.0, 7.0, gl_PointSize);
}
