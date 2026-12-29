#version 460

// Paint on primed linen. Every dab is one syllable of somebody, laid in the order they were
// painted. The bristles run along the stroke, the paint is thicker at its edges, and what is being
// said right now is wet.

layout(location = 2) in vec3 in_placed_pos;
layout(location = 0) out vec4 out_color;

const int dabs = 55;
const int points = 10;

struct Dab {
    vec4 is;    // whose, how wide where it ends, where in its line it begins, how wet
    vec4 round; // a circle that all of it is in, how far it is worn
    vec4 joins; // how wide where it begins, whether a stroke goes on before it and after it
    vec2 path[points];
};
layout(std430, set = 1, binding = 0) readonly buffer Dabs { Dab all[]; };
layout(std430, set = 1, binding = 1) readonly buffer Now { vec4 hand; vec4 unused; };

const vec3 hues[5] = vec3[](vec3(0.62, 0.045, 0.018), vec3(0.80, 0.36, 0.015),
    vec3(0.010, 0.17, 0.125), vec3(0.018, 0.055, 0.34), vec3(0.60, 0.52, 0.40));

float grain(vec2 p)
{
    vec2 i = floor(p), f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    vec4 h = fract(sin(vec4(dot(i, vec2(127.1, 311.7)), dot(i + vec2(1, 0), vec2(127.1, 311.7)),
        dot(i + vec2(0, 1), vec2(127.1, 311.7)), dot(i + 1.0, vec2(127.1, 311.7)))) * 43758.5453);
    return mix(mix(h.x, h.y, f.x), mix(h.z, h.w, f.x), f.y) - 0.5;
}

void main()
{
    vec2 at = in_placed_pos.xy / 0.8284;

    // Linen, primed by hand, with some of it showing.
    vec2 threads = at * vec2(210.0, 200.0);
    float weave = 0.5 + 0.25 * sin(threads.x * 3.14) + 0.25 * sin(threads.y * 3.14);
    weave *= 0.8 + 0.5 * grain(threads * vec2(0.5, 0.07)) + 0.5 * grain(threads * vec2(0.07, 0.5));
    float primed = grain(at * vec2(1.3, 1.7)) + 0.5 * grain(at * vec2(4.0, 5.0) + 7.0);
    primed += 0.35 * grain(at * vec2(9.0, 60.0));
    float bare = smoothstep(-0.45, 0.35, primed);
    vec3 ground = mix(vec3(0.080, 0.064, 0.050), vec3(0.112, 0.094, 0.076), bare);
    ground *= 0.90 + 0.12 * weave;
    float height = 0.07 * weave + 0.05 * primed;
    vec3 c = ground;
    float wet = 0.0;

    for (int i = 0; i < dabs; ++i) {
        Dab dab = all[i];
        if (distance(at, dab.round.xy) > dab.round.z) {
            continue;
        }
        // How near it is to the stroke, on which side of it, and how far along.
        float nearest = 1e3, aside = 0.0, along = 0.0, goes = 0.0;
        vec2 end = vec2(0.0);
        for (int j = 0; j < points - 1; ++j) {
            vec2 a = dab.path[j], ab = dab.path[j + 1] - a;
            float far = max(length(ab), 1e-5);
            vec2 way = ab / far;
            float f = dot(at - a, way);
            float on = clamp(f, 0.0, far);
            float d = distance(at, a + way * on);
            if (d < nearest) {
                nearest = d;
                aside = dot(at - a, vec2(-way.y, way.x));
                along = goes + on;
                end = vec2(j == 0 ? min(f, 0.0) : 0.0, j == points - 2 ? max(f - far, 0.0) : 0.0);
            }
            goes += far;
        }
        int who = int(dab.is.x);
        float line = dab.is.z + along + end.x + end.y;
        float brush = mix(dab.joins.x, dab.is.y, clamp(along / goes, 0.0, 1.0));
        float wide = brush * (1.0 + 0.30 * grain(vec2(line * 7.0, float(who) * 3.0)));
        float s = aside / wide;
        // Every bristle leaves its own line and runs dry at its own place.
        float bristles = grain(vec2(s * 7.0 + float(who) * 13.0, line * 1.1))
            + 0.45 * grain(vec2(s * 17.0 + float(who) * 7.0, line * 2.2));
        float ragged = 0.05 * grain(vec2(s * 14.0, 3.0 * float(who)));
        // How far past its ends it is. Bristles leave the linen one by one, but where a stroke goes
        // on round a bend there is only a wedge between two dabs to be filled.
        float wedge = 0.55 * abs(aside);
        float before = dab.joins.y > 0.5 ? -end.x - wedge : ragged - along - end.x;
        float after = dab.joins.z > 0.5 ? end.y - wedge : ragged + along + end.y - goes;
        float ends = max(before, after);
        float edge = 1.0 - abs(s) - 0.16 * grain(vec2(line * 30.0, sign(s) * 5.0 + float(who)));
        float covers = smoothstep(0.0, 0.10, edge) * smoothstep(0.016, 0.004, ends);
        if (covers < 0.01) {
            continue;
        }
        float dry = mix(-1.35, 0.10, dab.round.w) + 0.28 * smoothstep(0.075, 0.045, brush);
        covers *= smoothstep(dry - 0.10, dry + 0.16, bristles + 0.22 * (0.5 - weave));

        // It took some of what was under it along.
        float took = 0.10 + 0.35 * smoothstep(0.05, 0.6, bristles);
        vec3 paint = hues[who] * (1.0 + 1.25 * bristles) + 0.035 * max(bristles, 0.0);
        paint = mix(paint, c, took * 0.38);
        paint = mix(paint, paint * 1.25 + vec3(0.03, 0.02, 0.01), dab.is.w);
        c = mix(c, paint, covers);
        float ridge = (0.55 + 0.30 * pow(abs(s), 4.0)) * smoothstep(0.0, 0.40, edge);
        ridge += 0.24 * bristles;
        float thick = (0.7 + 4.0 * brush) * (1.0 - 0.45 * dab.round.w);
        height = mix(height, 0.10 + ridge * thick, covers);
        wet = mix(wet, dab.is.w, covers);
    }

    vec2 slope = vec2(dFdx(height), -dFdy(height)) / max(fwidth(in_placed_pos.x), 1e-6) * 0.0110;
    vec3 normal = normalize(vec3(-clamp(slope, -1.5, 1.5), 1.0));
    vec3 lamp = normalize(vec3(-0.62, 0.62, 0.62));
    float light = max(dot(normal, lamp), 0.0) / lamp.z;
    float shine = pow(max(reflect(-lamp, normal).z, 0.0), 26.0);
    c *= 0.34 + 0.66 * light * light;
    c += (0.035 + 0.40 * wet) * shine * vec3(1.0, 0.97, 0.90);
    c *= 1.0 + 0.35 * wet;

    // The brush, only a ring of its paint.
    float from = abs(distance(at, hand.xy) - 0.085);
    c = mix(c, hues[int(hand.w)] * 2.0 + 0.1, hand.z * smoothstep(0.0055, 0.0025, from));

    c *= 1.0 - 0.13 * dot(at * vec2(0.55, 0.9), at * vec2(0.55, 0.9));
    c = c * (2.51 * c + 0.03) / (c * (2.43 * c + 0.59) + 0.14);
    out_color = vec4(c, 1.0);
}
