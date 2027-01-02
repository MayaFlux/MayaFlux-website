#version 460

// One grain of one of the hungry. It is a heap, and it goes by rolling over itself.

layout(set = 0, binding = 0) uniform View { mat4 view; mat4 projection; mat4 geometry; };
layout(set = 1, binding = 0, std430) readonly buffer Told { vec4 told[]; };
layout(set = 1, binding = 1, std430) readonly buffer Hungries { vec4 hungry[]; };
layout(location = 0) out vec3 colour;
layout(location = 1) out float round_;
layout(location = 2) flat out float who_;

const uint GRAINS = 120000u;

float chance(uint n)
{
    n = (n ^ 61u) ^ (n >> 16u);
    n *= 9u;
    n ^= n >> 4u;
    n *= 0x27d4eb2du;
    n ^= n >> 15u;
    return float(n) / 4294967295.0;
}

/** How high the land is, as in between.glsl. */
float lie(vec2 p)
{
    return 0.050 + 0.028 * sin(p.x * 3.1 + 1.2 * sin(p.y * 2.3)) + 0.018 * sin(p.y * 5.3 + p.x * 2.1);
}

float lumps(vec3 p, float who)
{
    vec3 q = p * 2.6 + who * vec3(1.7, 3.1, 2.3);
    return sin(q.x + 1.3 * sin(q.y)) * sin(q.y * 1.3 + 1.1 * sin(q.z)) * sin(q.z * 1.1 + q.x);
}

void main()
{
    uint n = gl_VertexIndex / GRAINS;
    uint k = gl_VertexIndex % GRAINS;
    vec4 heap = hungry[2u * n];
    vec4 way = hungry[2u * n + 1u];
    gl_PointSize = 1.0;
    who_ = chance(k * 43u + n);
    colour = vec3(0.0);
    round_ = 0.0;
    gl_Position = vec4(2.0, 2.0, 2.0, 1.0);
    if (heap.z <= 0.0)
        return;

    // Evenly over a ball. No two of them are lumpy in the same way, and a few grains have come loose.
    float up = 1.0 - 2.0 * (float(k) + 0.5) / float(GRAINS);
    float round_it = 2.39996323 * float(k);
    vec3 d = vec3(sqrt(1.0 - up * up) * cos(round_it), up, sqrt(1.0 - up * up) * sin(round_it));
    float who = float(n) * 1.37;
    float large = lumps(d * 0.55, who) + 0.5 * lumps(d * 1.1 + 3.0, who + 5.0);
    float small = lumps(d * 2.9, who + 9.0);
    float out_ = 1.0 + 0.42 * large + 0.07 * small - 0.10 * chance(k * 5u);

    // It rolls the way it goes.
    vec2 on = length(way.xy) > 1e-4 ? normalize(way.xy) : vec2(1.0, 0.0);
    vec3 axis = vec3(on.y, 0.0, -on.x);
    float a = way.z;
    vec3 r = d * cos(a) + cross(axis, d) * sin(a) + axis * dot(axis, d) * (1.0 - cos(a));

    // It is heavy: flat below, wider than it is high, and drawn out behind. One that dies runs out over the ground.
    float falls = heap.w < 0.0 ? 1.0 + heap.w : 0.0;
    float behind = max(-dot(r.xz, on), 0.0);
    float drags = behind * behind * (0.55 + 0.5 * chance(k * 29u)) + 1.5 * pow(chance(k * 3u + n), 26.0);
    vec3 p = r * out_ * heap.z;
    p.y = (p.y > 0.0 ? p.y * 0.66 * (1.0 - 0.55 * behind * behind) : p.y * 0.18) * (1.0 - 0.94 * falls);
    p.xz *= 1.10 + falls * (0.6 + 1.3 * chance(k * 13u));
    p.xz -= on * drags * heap.z * (1.0 - falls);
    p += vec3(heap.x, 0.0, heap.y);
    p.y = max(p.y, 0.0) + lie(p.xz) + 0.002 + 0.004 * chance(k * 31u);

    // What it has eaten glows in it, grain by grain, most of it low down and in the folds.
    float deep = smoothstep(0.35, -0.35, large + 0.4 * small);
    float ember = step(1.0 - (0.06 + 0.50 * clamp(heap.w, 0.0, 1.3) * deep), chance(k * 19u));
    vec3 dark = mix(vec3(0.060, 0.056, 0.078), vec3(0.235, 0.205, 0.240), pow(chance(k * 17u), 2.0));
    vec3 inside = mix(vec3(0.60, 0.10, 0.04), vec3(0.98, 0.40, 0.12), chance(k * 23u));
    colour = mix(dark, inside, ember);
    vec3 dust = mix(vec3(0.50, 0.42, 0.35), vec3(0.80, 0.72, 0.60), chance(k * 37u));
    colour = mix(colour, dust, smoothstep(0.25, 1.0, falls));
    colour *= 0.50 + 0.62 * max(dot(normalize(r + vec3(0.0, 0.25, 0.0)), normalize(vec3(0.5, 0.75, 0.3))), 0.0);
    colour *= 0.70 + 0.30 * smoothstep(-0.3, 0.5, large);

    vec4 seen = view * vec4(p, 1.0);
    gl_Position = projection * seen;
    float wide = mix(0.0015, 0.0025, chance(k * 41u));
    float high = told[13].w;
    float size = wide * abs(projection[1][1]) * 0.5 * high / max(-seen.z, 0.01);
    gl_PointSize = clamp(size, 1.5, 0.022 * high);
    round_ = smoothstep(4.0, 9.0, gl_PointSize);
}
