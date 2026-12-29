#version 460

// Five cloths that hang in a room, and the threads between them. A cloth is woven both ways of what
// its own voice did, the newest at one corner. A call pulls it out towards somebody, waiting makes
// it sag, and when it is let go it swings and ripples.

layout(location = 2) in vec3 in_placed_pos;
layout(location = 0) out vec4 out_color;

const int people = 5;
const int threads = 13;
const int kept = 512;

struct Hangs {
    vec4 place;  // where, how large, how it is turned
    vec4 pulled; // to where, how far it sags, how much it shakes
};
struct Thread {
    vec4 people;  // who (-1 for none), whom, how tight, how loud
    vec4 through; // where a hand has it, and whether one does
};
// for every moment and voice: x how loud, y how much it hisses, z how far it bends from its height
layout(std430, set = 1, binding = 0) readonly buffer Moments { vec4 moments[]; };
layout(std430, set = 1, binding = 1) readonly buffer Told {
    vec4 newest; // the moment, seconds
    Hangs hangs[people];
    Thread between[threads];
};

const vec3 warps[people] = vec3[](vec3(1.00, 0.20, 0.10), vec3(1.00, 0.62, 0.10),
    vec3(0.10, 0.78, 0.55), vec3(0.16, 0.38, 1.00), vec3(0.80, 0.72, 0.62));
const vec3 wefts[people] = vec3[](vec3(0.95, 0.72, 0.60), vec3(0.62, 0.20, 0.10),
    vec3(0.08, 0.30, 0.62), vec3(0.72, 0.80, 0.95), vec3(0.42, 0.20, 0.46));

float grain(vec2 p)
{
    vec2 i = floor(p), f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    vec4 h = fract(sin(vec4(dot(i, vec2(127.1, 311.7)), dot(i + vec2(1, 0), vec2(127.1, 311.7)),
        dot(i + vec2(0, 1), vec2(127.1, 311.7)), dot(i + 1.0, vec2(127.1, 311.7)))) * 43758.5453);
    return mix(mix(h.x, h.y, f.x), mix(h.z, h.w, f.x), f.y) - 0.5;
}

vec4 moment(int who, float age)
{
    age = clamp(age, 0.0, float(kept - 3));
    int whole = int(age), last = int(newest.x) + 2 * kept;
    return mix(moments[((last - whole) % kept) * people + who],
        moments[((last - whole - 1) % kept) * people + who], fract(age));
}

// Which part of a cloth is here, once it has been pulled, has sagged and swings.
vec2 part_of(int who, vec2 at)
{
    vec4 place = hangs[who].place, pulled = hangs[who].pulled;
    vec2 q = at - place.xy;
    float size = place.z, far = length(pulled.xy);
    if (far > 1e-3) {
        // One side is drawn out, narrower the further it goes. The other side hardly notices.
        vec2 way = pulled.xy / far, beside = vec2(-way.y, way.x);
        float along = dot(q, way), off = dot(q, beside);
        float drawn = smoothstep(-0.25 * size, far + 0.85 * size, along);
        for (float side = -1.0; side < 2.0; side += 2.0) { // but it stays on its pins
            vec2 pin = q - size * vec2(0.84 * side, 0.66);
            drawn *= 1.0 - 0.98 * exp(-length(pin) / (0.42 * size));
        }
        float waist = 1.0 + 1.5 * drawn * min(far, 1.2);
        float uneven = sin(off * 31.0 * waist + 5.0 * grain(vec2(off * 6.0, float(who))));
        float gathers = 0.022 * drawn * uneven * min(3.0 * far, 1.0) * (1.0 - 0.6 * drawn);
        q = way * (along - far * drawn + gathers) + beside * off * waist;
    }
    // It hangs from above, so what sinks is the lower part, and most in the middle.
    float low = smoothstep(0.7 * size, -1.3 * size, q.y);
    q.y += pulled.z * low * (1.1 - 1.2 * q.x * q.x / (size * size));
    float swings = pulled.w * size * 0.10;
    q += swings * vec2(sin(q.y * 13.0 - newest.y * 9.0), 0.6 * sin(q.x * 17.0 + newest.y * 11.0));
    return q;
}

// How far inside a cloth a part of it is. It hangs from two points, and its lower hem is uneven.
float claim(int who, vec2 q)
{
    float size = hangs[who].place.z;
    vec2 u = q / size;
    float own = float(who);
    float wavy = 0.05 * sin(u.x * 6.5 + 2.0 * own) + 0.10 * grain(u * 1.7 + 9.0 * own);
    float top = 0.74 - 0.20 * max(1.0 - 1.35 * u.x * u.x, 0.0) - u.y;
    float bottom = u.y + 1.02 + wavy;
    float side = 0.94 - 0.10 * u.y * u.y + 0.5 * wavy - abs(u.x);
    float within = min(min(top, bottom), side);
    return size * (within - 0.05 * exp(-14.0 * abs(min(top, bottom) - side)));
}

// The folds that fall from the two points it hangs from, deeper while it sags.
float folds(int who, vec2 q)
{
    vec2 u = q / hangs[who].place.z;
    float deep = 0.0;
    for (float side = -1.0; side < 2.0; side += 2.0) {
        vec2 d = u - vec2(0.86 * side, 0.68);
        float turn = atan(d.x, -d.y);
        float each = turn * (7.0 + float(who % 3)) + side + 1.5 * grain(u * 1.3);
        deep += cos(each) * exp(-0.9 * length(d));
    }
    return deep * (0.5 + 1.6 * max(hangs[who].pulled.z, 0.0));
}

// A thread hangs between two places. x is how near it is, y how far along.
vec2 thread(vec2 at, vec2 a, vec2 b, float tight, float loud)
{
    vec2 way = b - a, beside = normalize(vec2(-way.y, way.x));
    beside *= beside.y > 0.0 ? -1.0 : 1.0;
    float along = clamp(dot(at - a, way) / dot(way, way), 0.0, 1.0);
    float belly = 4.0 * along * (1.0 - along);
    float hums = 0.010 * loud * sin(along * 44.0 - newest.y * 37.0);
    vec2 on = a + way * along + beside * belly * (0.20 * (1.0 - tight) + hums);
    return vec2(length(at - on), along);
}

void main()
{
    vec2 at = in_placed_pos.xy / 0.8284;

    // Who has this place, and who nearly has it.
    int first = -1;
    float most = 0.0, next = 0.0;
    vec2 q = vec2(0.0);
    float shade = 0.0;
    for (int who = 0; who < people; ++who) {
        vec2 part = part_of(who, at);
        float mine = claim(who, part);
        float behind = claim(who, part_of(who, at + vec2(-0.06, 0.09)));
        shade = max(shade, smoothstep(-0.16, 0.10, behind));
        if (mine > most) {
            next = most;
            most = mine;
            first = who;
            q = part;
        } else {
            next = max(next, mine);
        }
    }

    // The wall, with their shadows on it.
    vec3 c = mix(vec3(0.030, 0.026, 0.040), vec3(0.012, 0.012, 0.024), smoothstep(0.6, -1.0, at.y));
    c *= (1.0 - 0.65 * shade) * (1.0 + 0.25 * grain(at * vec2(240.0, 30.0)));

    float height = 0.0;
    vec3 colour = vec3(0.0);
    if (first >= 0) {
        float size = hangs[first].place.z, turn = hangs[first].place.w;
        vec2 m = mat2(cos(turn), sin(turn), -sin(turn), cos(turn)) * q / size;

        // Woven both ways of the same voice. Where it slid the threads slide. A hiss frays them.
        float odd = first % 2 == 0 ? 1.0 : -1.0;
        vec2 corner = vec2(odd, first == 2 ? -odd : odd);
        vec2 age = (corner * m + 1.15) * 150.0;
        float across = abs(age.x + 46.0 * moment(first, abs(age.y)).z);
        float up = abs(age.y + 46.0 * moment(first, abs(age.x)).z);
        float rough = grain(at * 90.0);
        vec4 warp = moment(first, across + 9.0 * moment(first, across).y * rough);
        vec4 weft = moment(first, up + 9.0 * moment(first, up).y * rough);

        // Cloth that nothing was said into yet is still cloth.
        float wider = 0.045 + 0.012 * float(first);
        float bare = 0.10 + 0.13 * smoothstep(0.3, 0.9, sin(age.x * wider) * sin(age.x * 0.023));
        float cross_wise = sin(age.y * wider + 1.0) * sin(age.y * 0.019);
        float bared = 0.10 + 0.13 * smoothstep(0.3, 0.9, cross_wise);
        float a = max(min(warp.x, 1.2), bare), b = max(min(weft.x, 1.2), bared);

        float fine = 1.0 - smoothstep(0.5, 1.6, 2.2 * max(fwidth(age.x), fwidth(age.y)));
        float over = 0.5 + 0.5 * fine * cos(age.x * 2.2) * cos(age.y * 2.2);
        float knot = a * b;
        float hem = smoothstep(0.0, 0.05, most);
        height = 0.55 * (a + b) + 0.7 * knot + 0.10 * over;
        height *= hem * smoothstep(0.0, 0.06, most - next);
        height += 0.85 * folds(first, q) + 0.9 * min(most, 0.06) / 0.06;
        float which = clamp(0.5 + 0.7 * (b - a) + 0.25 * (over - 0.5), 0.0, 1.0);
        colour = mix(warps[first], wefts[first], which);
        colour *= 0.10 + 0.55 * max(a, b) + 1.1 * knot;
        colour *= mix(0.35, 1.0, hem) * mix(1.0, 0.45, smoothstep(0.5, 0.2, size));
        colour *= mix(0.4, 1.0, smoothstep(0.0, 0.10, most - next));
    }

    vec2 slope = vec2(dFdx(height), -dFdy(height)) / max(fwidth(in_placed_pos.x), 1e-6) * 0.022;
    vec3 normal = normalize(vec3(-clamp(slope, -4.0, 4.0), 1.0));
    vec3 lamp = normalize(vec3(-0.55, 0.70, 0.60));
    if (first >= 0) {
        float light = max(dot(normal, lamp), 0.0);
        float shine = pow(max(dot(reflect(-lamp, normal), vec3(0.0, 0.0, 1.0)), 0.0), 20.0);
        vec3 gleam = shine * 0.10 * vec3(1.0, 0.92, 0.82) * (0.3 + length(colour));
        c = colour * (0.16 + 1.40 * light * light) + gleam;
    }

    // What they hang from.
    for (int who = 0; who < people; ++who) {
        vec4 place = hangs[who].place;
        for (float side = -1.0; side < 2.0; side += 2.0) {
            float pin = length(at - place.xy - place.z * vec2(0.84 * side, 0.72)) / 0.016;
            c = mix(c, vec3(0.75, 0.62, 0.42) * (1.1 - 0.7 * pin), smoothstep(1.0, 0.7, pin));
        }
    }

    // The threads, over everything.
    for (int i = 0; i < threads; ++i) {
        vec4 who = between[i].people, hand = between[i].through;
        if (who.x < -0.5) {
            continue;
        }
        Hangs one_end = hangs[int(who.x)], other_end = hangs[int(who.y)];
        vec2 a = one_end.place.xy + 0.35 * one_end.pulled.xy;
        bool loose = i == threads - 1;
        vec2 b = loose ? hand.xy : other_end.place.xy + 0.35 * other_end.pulled.xy;
        vec2 near = thread(at, a, b, loose ? 0.6 : who.z, who.w);
        if (!loose && hand.z > 0.5) {
            vec2 one = thread(at, a, hand.xy, 1.0, who.w);
            vec2 other = thread(at, hand.xy, b, 1.0, who.w);
            near = one.x < other.x ? one : other;
        }
        float wide = 0.0065 + 0.004 * who.w;
        float cord = smoothstep(wide, wide * 0.45, near.x);
        float twist = 0.6 + 0.4 * sin(near.y * 260.0 + near.x * 500.0);
        vec3 tint = mix(warps[int(who.x)], vec3(1.0, 0.93, 0.80), 0.55);
        c *= 1.0 - 0.45 * smoothstep(0.035, 0.0, near.x);
        c = mix(c, tint * twist * (0.40 + 0.9 * who.w), cord);
    }

    c *= 1.0 - 0.16 * dot(at * vec2(0.5, 0.8), at * vec2(0.5, 0.8));
    c = c * (2.51 * c + 0.03) / (c * (2.43 * c + 0.59) + 0.14);
    out_color = vec4(c, 1.0);
}
