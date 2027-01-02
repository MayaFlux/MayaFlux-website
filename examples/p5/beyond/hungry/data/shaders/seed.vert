#version 460

// Every seed asks the air where it is. Only those that fly are seen, and near by each is eight crumbs.

layout(set = 0, binding = 0) uniform View { mat4 view; mat4 projection; mat4 geometry; };
layout(set = 0, binding = 1, std430) readonly buffer Seeds { vec4 seeds[]; };
layout(set = 1, binding = 0, std430) readonly buffer Told { vec4 told[]; };
layout(location = 0) out vec3 colour;
layout(location = 1) out float round_;
layout(location = 2) flat out float who;

const uint CRUMBS = 8u;
const float BALL = 0.0045;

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
    vec4 seed = seeds[gl_VertexIndex / CRUMBS];
    uint k = gl_VertexIndex % CRUMBS;
    uint dice = gl_VertexIndex * 7u;
    float lens = abs(projection[1][1]) * 0.5 * told[13].w;
    float ball = BALL * lens / max(-(view * vec4(seed.xyz, 1.0)).z, 0.01);
    float many = clamp(0.16 * ball * ball, 1.0, float(CRUMBS));
    colour = seed.w > 1.5 ? vec3(0.86, 0.20, 0.07) : vec3(0.17, 0.18, 0.22);
    round_ = 0.0;
    who = chance(dice + 3u);
    gl_PointSize = 1.0;
    gl_Position = vec4(2.0, 2.0, 2.0, 1.0);
    if (seed.w < 0.5 || float(k) >= many)
        return;

    vec3 p = seed.xyz;
    float wide = BALL;
    if (many > 1.5) {
        float a = 6.2831853 * chance(dice);
        float h = 2.0 * chance(dice + 1u) - 1.0;
        p += vec3(sqrt(1.0 - h * h) * vec2(cos(a), sin(a)), h) * (seed.w > 3.5 ? 1.3 : 4.5) * BALL * pow(chance(dice + 2u), 0.5);
        wide *= mix(0.28, 0.44, chance(dice + 5u)) * sqrt(float(CRUMBS) / many);
    }
    vec4 seen = view * vec4(p, 1.0);
    gl_Position = projection * seen;
    gl_PointSize = clamp(wide * lens / max(-seen.z, 0.01), 1.5, 0.012 * told[13].w);
    round_ = smoothstep(4.0, 9.0, gl_PointSize);
}
