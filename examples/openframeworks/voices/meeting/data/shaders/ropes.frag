#version 460

// Five voices as ropes, on their way to where they will meet. A rope winds round the others as
// long as somebody speaks and is as thick as they are loud. What has not happened yet is already
// there, thin and dark, since it was found by running ahead. Where they met there is a knot.

layout(location = 2) in vec3 in_placed_pos;
layout(location = 0) out vec4 out_color;

const int voices = 5;
const int legs = 7;
const int ropes = 15;
const int samples = 64;

// for every leg, rope and part of it: x aside, y above, z how thick
layout(std430, set = 1, binding = 0) readonly buffer Paths { vec4 paths[]; };

struct Leg {
    vec4 ends;  // from where, to where
    vec4 state; // how it bends, how far they are, how old it is, and
                // 0 for none, 1 on the way, 2 they met, 3 they never did
};
layout(std430, set = 1, binding = 1) readonly buffer Told {
    vec4 now; // seconds, whether a hand holds them, how much they are together
    vec4 loud[2];
    Leg all[legs];
};

const vec3 hues[voices] = vec3[](vec3(0.98, 0.27, 0.14), vec3(0.96, 0.66, 0.18),
    vec3(0.16, 0.66, 0.52), vec3(0.22, 0.42, 0.92), vec3(0.86, 0.80, 0.70));

float grain(vec2 p)
{
    vec2 i = floor(p), f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    vec4 h = fract(sin(vec4(dot(i, vec2(127.1, 311.7)), dot(i + vec2(1, 0), vec2(127.1, 311.7)),
        dot(i + vec2(0, 1), vec2(127.1, 311.7)), dot(i + 1.0, vec2(127.1, 311.7)))) * 43758.5453);
    return mix(mix(h.x, h.y, f.x), mix(h.z, h.w, f.x), f.y) - 0.5;
}

struct Seen {
    float high;   // how near to the eye
    vec3 normal;
    vec3 colour;
    float glows;
};

// One leg. A point is only near a few parts of each rope, and those are measured.
void look(int which, vec2 at, bool shade, inout Seen seen)
{
    Leg leg = all[which];
    vec2 way = leg.ends.zw - leg.ends.xy;
    float far = length(way);
    if (leg.state.w < 0.5 || far < 1e-3) {
        return;
    }
    way /= far;
    vec2 beside = vec2(-way.y, way.x), from = at - leg.ends.xy;
    vec2 p = vec2(dot(from, way), dot(from, beside));
    float about = p.x / far, each = 1.0 / float(samples - 1);
    float off = p.y - 4.0 * leg.state.x * about * (1.0 - about);
    if (about < -0.04 || about > 1.04 || abs(off) > 0.33) {
        return;
    }
    float old = exp(-0.035 * max(leg.state.z - 10.0, 0.0));
    bool fresh = leg.state.z < 3.0 && !shade;
    int middle = int(about / each);
    int reaches = shade ? 1 : clamp(int(0.05 / (far * each)) + 1, 2, 5);
    for (int rope = 0; rope < (fresh ? ropes : voices); ++rope) {
        bool other = rope >= voices;
        int who = other ? (rope - voices) / 2 : rope;
        int first = (which * ropes + rope) * samples;
        if (paths[first + 1].z < 0.01) {
            continue;
        }
        float nearest = 1e3, along = 0.0, aside = 0.0;
        vec2 goes = vec2(1.0, 0.0);
        vec4 here = vec4(0.0);
        for (int i = max(middle - reaches, 0); i <= min(middle + reaches, samples - 2); ++i) {
            vec4 one = paths[first + i], next = paths[first + i + 1];
            float t = float(i) * each, u = t + each;
            vec2 a = vec2(t * far, one.x + 4.0 * leg.state.x * t * (1.0 - t));
            vec2 b = vec2(u * far, next.x + 4.0 * leg.state.x * u * (1.0 - u));
            vec2 ab = b - a;
            float f = clamp(dot(p - a, ab) / dot(ab, ab), 0.0, 1.0);
            vec2 to = p - a - ab * f;
            if (length(to) < nearest) {
                nearest = length(to);
                goes = normalize(ab);
                aside = dot(to, vec2(-goes.y, goes.x));
                along = t + f * each;
                here = mix(one, next, f);
            }
        }
        // What has been said ends in a tip, and from there it is only a line.
        float left = (leg.state.y - along) * far;
        float gone = leg.state.y >= 1.0 ? 1.0 : clamp(left / 0.045, 0.0, 1.0);
        gone = sqrt(gone * (2.0 - gone));
        float thick = other ? 0.0025 : mix(0.0075, 0.010 + 0.025 * here.z, gone);
        bool goes_on = leg.state.w < 1.5 && !other;
        float voice = loud[who / 4][who % 4];
        float head = goes_on ? exp(-abs(along - leg.state.y) * far * 16.0) : 0.0;
        thick *= 1.0 + 0.30 * head * voice * gone;
        float within = nearest / thick;
        if (within > 1.0) {
            continue;
        }
        float round = sqrt(1.0 - within * within);
        float high = here.y + thick * round - (other ? 0.5 : 0.0);
        if (high < seen.high) {
            continue;
        }
        // It is laid of strands, and they run round it.
        float side = asin(clamp(aside / thick, -1.0, 1.0));
        float lay = sin(along * far * 190.0 + side * 2.0);
        float hair = grain(vec2(along * far * 240.0, side * 14.0 + float(rope) * 9.0));
        vec2 across = way * -goes.y + beside * goes.x, forth = way * goes.x + beside * goes.y;
        vec3 normal = vec3(across * aside / thick, round);
        normal.xy += 0.34 * gone * lay * forth;
        seen.high = high;
        seen.normal = normalize(normal);
        vec3 worn = mix(hues[who], vec3(0.42, 0.33, 0.25), 0.18 + 0.30 * (1.0 - old));
        vec3 ahead = mix(vec3(0.16, 0.14, 0.17), hues[who], 0.35);
        seen.colour = mix(ahead, worn * (0.80 + 0.20 * lay + 0.35 * hair), gone);
        seen.glows = head * (0.15 + 0.8 * voice);
        if (other) {
            seen.colour = hues[who] * exp(-1.4 * leg.state.z);
            seen.glows = 0.5;
        }
    }
}

// A knot is a ball that all of them are wound round. Before they are there it is only a place.
void knot(int which, vec2 at, bool shade, inout Seen seen)
{
    Leg leg = all[which];
    if (leg.state.w < 0.5 || leg.state.w > 2.5) {
        return;
    }
    vec2 from = at - leg.ends.zw;
    float far = length(from);
    if (leg.state.w < 1.5) {
        float near = 0.085 + 0.10 * (1.0 - leg.state.y) + 0.004 * sin(now.x * 5.0);
        if (abs(far - near) < 0.0035 && !shade) {
            seen.high = 0.4;
            seen.normal = vec3(0.0, 0.0, 1.0);
            seen.colour = vec3(0.95, 0.88, 0.74) * (0.35 + 0.65 * leg.state.y);
            seen.glows = 0.25;
        }
        return;
    }
    bool newest = leg.state.z < 10.0;
    float swells = newest ? now.z * (0.030 + 0.020 * now.y) : 0.0;
    float size = 0.088 + swells;
    if (far > size) {
        return;
    }
    float round = sqrt(1.0 - far * far / (size * size));
    vec3 ball = vec3(from / size, round);
    float turn = 1.9 * float(which) + (newest ? 0.7 * now.z : 0.0);
    ball.xy = mat2(cos(turn), sin(turn), -sin(turn), cos(turn)) * ball.xy;
    float high = 0.30 + size * round;
    if (high < seen.high) {
        return;
    }
    // Each goes round it twice, over and under the others.
    float best = -1.0;
    for (int turns = 0; turns < 2 * voices; ++turns) {
        int who = turns % voices;
        float tilt = 0.628 * float(turns) + 0.3;
        vec3 axis = normalize(vec3(cos(tilt), sin(tilt), 0.75 * cos(2.3 * float(turns))));
        float over = dot(ball, axis) / 0.24;
        if (abs(over) > 1.0) {
            continue;
        }
        vec3 round_it = normalize(cross(axis, vec3(0.3, 0.2, 0.9)));
        float place = atan(dot(ball, cross(axis, round_it)), dot(ball, round_it));
        float lies = sqrt(1.0 - over * over); // the last one lies over those before it
        if (lies > 0.12) {
            best = lies;
            float lay = sin(place * 22.0 + over * 2.0);
            vec3 worn = mix(hues[who], vec3(0.42, 0.33, 0.25), 0.18);
            seen.colour = worn * (0.25 + 0.65 * lies + 0.16 * lay);
            seen.normal = normalize(vec3(from / size, round) + axis * over * 0.9);
            seen.glows = newest ? 0.7 * now.z * loud[who / 4][who % 4] : 0.0;
        }
    }
    if (best < -0.99) {
        seen.colour = vec3(0.05, 0.04, 0.04);
        seen.normal = vec3(from / size, round);
        seen.glows = 0.0;
    }
    seen.high = high;
}

void main()
{
    vec2 at = in_placed_pos.xy / 0.8284;

    Seen seen = Seen(-0.45, vec3(0.0, 0.0, 1.0), vec3(0.0), 0.0);
    Seen dark = seen;
    vec2 behind = at + vec2(-0.030, 0.045);
    for (int leg = 0; leg < legs; ++leg) {
        look(leg, at, false, seen);
        knot(leg, at, false, seen);
        look(leg, behind, true, dark);
        knot(leg, behind, true, dark);
    }

    // The wall behind, rough like plaster.
    float rough = grain(at * 7.0) * 0.5 + grain(at * 31.0) * 0.3 + grain(at * 140.0) * 0.25;
    vec3 c = mix(vec3(0.052, 0.040, 0.040), vec3(0.018, 0.017, 0.027), smoothstep(0.9, -1.0, at.y));
    c *= 1.0 + 0.55 * rough;
    float shadow = smoothstep(-0.45, -0.15, dark.high);
    if (seen.high < -0.449) {
        c *= 1.0 - 0.62 * shadow;
    } else {
        vec3 lamp = normalize(vec3(-0.50, 0.72, 0.62));
        float light = max(dot(seen.normal, lamp), 0.0);
        vec3 mirrored = reflect(-lamp, seen.normal);
        float shine = pow(max(mirrored.z, 0.0), 14.0);
        float under = smoothstep(0.02, 0.10, dark.high - seen.high);
        float deep = mix(0.55, 1.0, smoothstep(-0.25, 0.25, seen.high));
        c = seen.colour * (0.07 + 1.25 * light * light * (1.0 - 0.70 * under)) * deep;
        c += 0.10 * shine * (1.0 - under) * vec3(1.0, 0.94, 0.84);
        c += seen.colour * seen.glows;
    }

    c *= 1.0 - 0.17 * dot(at * vec2(0.5, 0.8), at * vec2(0.5, 0.8));
    c = c * (2.51 * c + 0.03) / (c * (2.43 * c + 0.59) + 0.14);
    out_color = vec4(c, 1.0);
}
