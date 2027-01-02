#version 460

// One crumb. Near by, every grain of the ground is twenty seven of them. Far off one is enough.

layout(set = 0, binding = 0) uniform View { mat4 view; mat4 projection; mat4 geometry; };
layout(set = 1, binding = 0, std430) readonly buffer Told { vec4 told[]; };
layout(set = 1, binding = 1, std430) readonly buffer Ground { float ground[]; };
layout(location = 0) out vec3 colour;
layout(location = 1) out float round_;
layout(location = 2) flat out float who;

const uint CRUMBS = 27u;
const float ROOM = 2.0 / 768.0;

float chance(uint n)
{
    n = (n ^ 61u) ^ (n >> 16u);
    n *= 9u;
    n ^= n >> 4u;
    n *= 0x27d4eb2du;
    n ^= n >> 15u;
    return float(n) / 4294967295.0;
}

void main()
{
    uint i = gl_VertexIndex / CRUMBS;
    uint k = gl_VertexIndex % CRUMBS;
    uint b = i * 18u;
    uint dice = gl_VertexIndex * 7u;
    vec3 p = vec3(ground[b], ground[b + 1u], ground[b + 2u]);
    colour = vec3(ground[b + 3u], ground[b + 4u], ground[b + 5u]);
    float life = ground[b + 8u];
    vec3 normal = vec3(ground[b + 10u], ground[b + 11u], ground[b + 12u]);

    // How many pixels a grain has to itself decides how many crumbs are worth it.
    float lens = abs(projection[1][1]) * 0.5 * told[13].w;
    float room = ROOM * lens / max(-(view * vec4(p, 1.0)).z, 0.01);
    float many = clamp(0.37 * room * room, 1.0, float(CRUMBS));
    round_ = 0.0;
    who = chance(dice + 3u);
    gl_PointSize = 1.0;
    gl_Position = vec4(2.0, 2.0, 2.0, 1.0);
    if (float(k) >= many)
        return;

    // Together they lie where one ball would, and take up as much room as it did.
    float ball = mix(0.0042, 0.0062, life);
    float wide = ball;
    if (many > 1.5) {
        float a = 6.2831853 * chance(dice);
        float h = 2.0 * chance(dice + 1u) - 1.0;
        vec3 off = vec3(sqrt(1.0 - h * h) * vec2(cos(a), sin(a)), h).xzy;
        off *= 0.72 * ball * pow(chance(dice + 2u), 0.4);
        // On bare ground they lie flat and side by side, and only what lives is as high as it is wide.
        float stands = smoothstep(0.02, 0.30, life);
        uint n = k * 7u % 25u;
        vec2 beside = (vec2(n % 5u, n / 5u) + vec2(chance(dice), chance(dice + 1u))) / 5.0 - 0.5;
        off = mix(vec3(beside.x, 0.0, beside.y) * 1.1 * ROOM, off, stands);
        p += off;
        p.y -= dot(normal.xz, off.xz) / max(normal.y, 0.3) * (1.0 - stands);
        // One in three lies further down, so that you never look through.
        if (k % 3u == 2u)
            p.y -= life * (0.018 + 0.045 * chance(i)) * sqrt(chance(dice + 6u));
        wide *= mix(0.18, 0.29, chance(dice + 5u)) * sqrt(float(CRUMBS) / many);
    }

    vec4 seen = view * vec4(p, 1.0);
    gl_Position = projection * seen;
    gl_PointSize = clamp(wide * lens / max(-seen.z, 0.01), 1.5, 0.018 * told[13].w);
    round_ = smoothstep(4.0, 9.0, gl_PointSize);
}
