#version 460

layout(location = 0) in vec3 in_place;
layout(location = 1) in vec3 in_normal;
layout(location = 2) in vec3 in_thread;
layout(location = 3) in vec4 in_rift;
layout(location = 4) in vec2 in_shade;
layout(location = 5) in float in_glow;
layout(location = 0) out vec4 out_color;

layout(set = 0, binding = 0) uniform RenderTransformBlock { mat4 view; mat4 projection; mat4 geometry; } transform;

const float pi = 3.14159265;

float hash(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453); }
float noise(vec2 p)
{
    vec2 i = floor(p), f = fract(p); f = f * f * (3.0 - 2.0 * f);
    return mix(mix(hash(i), hash(i + vec2(1, 0)), f.x), mix(hash(i + vec2(0, 1)), hash(i + vec2(1, 1)), f.x), f.y);
}

void main()
{
    // Between the two sides of a tear a thread has parted.
    if (in_rift.y > 0.999 && abs(in_rift.x) < 0.999) discard;

    float id = round(in_thread.z);
    vec3 eye = normalize(inverse(transform.view)[3].xyz - in_place);
    vec3 n = normalize(in_normal);

    // Spun: fine fibres wind about it, as far as the eye can tell them apart.
    float near = 1.0 - smoothstep(0.15, 0.5, fwidth(in_thread.x));
    float ply = sin(2.0 * pi * (in_thread.x * 1.6 + in_thread.y) + 6.0 * hash(vec2(id, 1.0)));
    n = normalize(n + 0.28 * near * ply * normalize(cross(n, vec3(0.3, 1.0, 0.2))));

    // Undyed flax: no two threads are the same.
    float tone = 0.80 + 0.36 * (hash(vec2(id, 3.0)) - 0.5) + 0.30 * (noise(vec2(in_thread.x * 0.12, id)) - 0.5) + 0.07 * near * ply;
    vec3 flax = mix(vec3(0.46, 0.36, 0.25), vec3(0.74, 0.65, 0.52), clamp(tone, 0.0, 1.2));
    bool cord = in_rift.w > 0.5;
    if (cord) flax = vec3(0.55, 0.035, 0.03) * (0.85 + 0.25 * ply);

    vec3 key = normalize(vec3(-0.85, 0.5, 0.42));
    float shade = in_shade.x, deep = in_shade.y * in_shade.y;
    float facing = max((dot(n, key) + 0.15) / 1.15, 0.0);
    vec3 half_ = normalize(key + eye);
    float gleam = pow(max(dot(n, half_), 0.0), 36.0);
    float rim = pow(1.0 - max(dot(n, eye), 0.0), 3.0);

    // The room behind is lit, and it comes round and through the threads.
    vec3 lamp = vec3(0.75, 0.55, -1.1) - in_place;
    float reach = 1.0 / (0.35 + 0.8 * dot(lamp, lamp));
    float through = pow(max(dot(normalize(lamp), -eye), 0.0), 2.0) * reach;
    float round_ = max(dot(n, normalize(lamp)) + 0.35, 0.0) * reach;

    vec3 c = flax * vec3(0.035, 0.045, 0.070) * deep;
    c += flax * vec3(1.75, 1.80, 1.95) * facing * shade * deep;
    c += flax * vec3(1.0, 0.50, 0.17) * (1.7 * in_glow * (0.35 + 0.65 * deep) + 0.5 * through + 0.8 * round_);
    c += vec3(0.95, 0.97, 1.0) * gleam * (cord ? 0.35 : 0.12) * shade * deep;
    c += vec3(1.0, 0.62, 0.30) * rim * (0.03 + 0.30 * through + 0.25 * in_rift.z * reach);

    c = c * (2.51 * c + 0.03) / (c * (2.43 * c + 0.59) + 0.14);
    out_color = vec4(c, 1.0);
}
