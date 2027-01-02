#version 460

// The five bodies as marks, the threads between them, and how long it has lived without you.

layout(set = 1, binding = 0, std430) readonly buffer Told { vec4 told[]; };
layout(location = 0) in vec2 at;
layout(location = 0) out vec4 colour;

vec2 middle() { return vec2(-told[12].x + 0.36, -0.62); }
vec2 mark(int n) { return middle() + 0.19 * vec2(sin(1.2566 * float(n) - 2.1991), cos(1.2566 * float(n) - 2.1991)); }

const vec3 INK = vec3(0.019, 0.022, 0.030);
const vec3 LIVES = vec3(0.79, 0.093, 0.010);

void lay(vec3 c, float much) { colour = mix(colour, vec4(c, 1.0), clamp(much, 0.0, 1.0)); }

/** A thread from one mark to another, bowed to its own side, with something running along it. */
void thread(vec2 p, vec2 from, vec2 to, vec3 c, float much)
{
    vec2 way = to - from;
    float t = clamp(dot(p - from, way) / dot(way, way), 0.0, 1.0);
    vec2 on = from + way * t + normalize(vec2(-way.y, way.x)) * 0.13 * t * (1.0 - t);
    float off = length(p - on);
    float runs = 0.5 + 0.5 * sin((t * 3.0 - told[0].x * 1.2) * 6.2831853);
    lay(c, much * (1.0 - smoothstep(0.003, 0.006, off - 0.005 * runs)) * step(0.16, t) * step(t, 0.84));
}

void main()
{
    vec2 p = vec2(at.x * told[12].x, at.y);
    colour = vec4(INK, 0.0);
    if (length(p - middle()) > 0.34) {
        // Your hand, while it gives.
        float off = length(p - told[12].zw);
        if (told[1].w < 0.5 || off > 0.06)
            discard;
        colour = vec4(LIVES, 1.0 - smoothstep(0.003, 0.006, abs(off - 0.045)));
        return;
    }

    colour = vec4(0.74, 0.76, 0.72, 0.72 * (1.0 - smoothstep(0.31, 0.335, length(p - middle()))));
    for (int from = 0; from < 5; ++from)
        for (int to = 0; to < 5; ++to)
            if (told[2 + 2 * from + to / 4][to % 4] > 0.5)
                thread(p, mark(from), mark(to), LIVES, 1.0);
    if (told[12].y >= 0.0)
        thread(p, mark(int(told[12].y)), told[12].zw, INK, 0.7);

    // Ground is a bar, air a ring, the swarm a handful of dots, memory something that fades behind itself, and the hungry a heap.
    vec2 g = abs(p - mark(0)) - vec2(0.034, 0.009);
    lay(INK, 1.0 - smoothstep(0.0, 0.004, max(g.x, g.y)));
    lay(INK, 1.0 - smoothstep(0.004, 0.008, abs(length(p - mark(1)) - 0.028)));
    for (int n = 0; n < 7; ++n) {
        vec2 dot_ = mark(2) + 0.011 * sqrt(float(n) * 1.3) * vec2(cos(float(n) * 2.4), sin(float(n) * 2.4)) * 1.1;
        lay(INK, 1.0 - smoothstep(0.005, 0.008, length(p - dot_)));
    }

    for (int n = 0; n < 3; ++n) {
        vec2 b = abs(p - mark(3) - vec2(0.020 - 0.018 * float(n), 0.0)) - vec2(0.004, 0.026 - 0.007 * float(n));
        lay(INK, (1.0 - 0.28 * float(n)) * (1.0 - smoothstep(0.0, 0.004, max(b.x, b.y))));
    }

    vec2 heap = p - mark(4) + vec2(0.0, 0.020);
    lay(INK, (1.0 - smoothstep(0.034, 0.038, length(heap * vec2(1.0, 1.25)))) * smoothstep(-0.002, 0.002, heap.y));

    // Round them, the two minutes it has to live without you. It fades when the ground does.
    vec2 q = p - middle();
    float turn = fract(atan(q.x, q.y) / 6.2831853);
    float band = 1.0 - smoothstep(0.003, 0.006, abs(length(q) - 0.31));
    bool lives = told[0].y > 0.0 && told[1].y > 0.004;
    lay(INK, 0.15 * band);
    lay(lives ? LIVES : INK, band * (lives ? 1.0 : 0.3) * step(turn, told[0].w / 120.0));
}
