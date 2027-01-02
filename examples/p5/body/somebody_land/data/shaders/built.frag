#version 460

// The same lamp and the same air as on the land, so that they stand in it.

layout(set = 0, binding = 0) uniform View
{
    mat4 view;
    mat4 projection;
    mat4 geometry;
};

layout(location = 0) in vec3 place;
layout(location = 1) in vec3 facing;
layout(location = 2) in vec3 on_it;
layout(location = 3) flat in ivec2 what;
layout(location = 4) flat in vec2 own;
layout(location = 0) out vec4 colour;

const int TREE = 0, CYPRESS = 1, UNDERGROWTH = 2, HOUSE = 3, TOWER = 4;
const int BARK = 0, LEAF = 1, BLADE = 2, FLOWER = 3, WALL = 4, ROOF = 5;
const float FAR = 9.0;
const vec3 LAMP = normalize(vec3(-0.55, 0.65, 0.60));

float chance(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7)) + own.x * 17.0) * 43758.5453); }

float cloudy(vec2 p)
{
    vec2 c = floor(p), f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    return mix(mix(chance(c), chance(c + vec2(1, 0)), f.x),
        mix(chance(c + vec2(0, 1)), chance(c + vec2(1, 1)), f.x), f.y);
}

/** Courses of stones or shingles: how deep the joint is, and which one it is. */
vec2 laid(vec2 p, vec2 size, float soft, out vec2 one)
{
    p /= size;
    p.x += 0.5 * mod(floor(p.y), 2.0) + 0.25 * chance(vec2(floor(p.y), 3.0));
    one = floor(p);
    vec2 edge = min(fract(p), 1.0 - fract(p)) * size;
    return vec2(smoothstep(0.0, soft, min(edge.x, edge.y)), fract(p.y));
}

void main()
{
    vec3 eye = inverse(view)[3].xyz;
    vec3 ray = place - eye;
    float away = length(ray);
    ray /= away;
    vec3 normal = normalize(facing);
    if (dot(normal, ray) > 0.0 && what.y != LEAF)
        normal = -normal;

    vec3 stuff = vec3(0.2);
    vec3 lights = vec3(0.0);
    float through = 0.0; // light that comes through from behind
    float open_ = 1.0; // how much of the sky it sees

    if (what.y == BARK) {
        float furrow = 0.5 + 0.5 * sin(on_it.x * 5.0 + 3.0 * sin(on_it.y * 30.0));
        stuff = mix(vec3(0.050, 0.030, 0.022), vec3(0.170, 0.115, 0.080), furrow);
        open_ = 0.55;
    } else if (what.y == LEAF) {
        // Olive, oak, and now and then one in blossom or in autumn.
        vec3 a = mix(vec3(0.060, 0.095, 0.030), vec3(0.115, 0.135, 0.060), own.y);
        vec3 b = mix(vec3(0.026, 0.070, 0.036), vec3(0.090, 0.120, 0.034), own.y);
        vec3 c = mix(vec3(0.340, 0.130, 0.030), vec3(0.420, 0.230, 0.050), own.y);
        vec3 d = mix(vec3(0.480, 0.300, 0.330), vec3(0.620, 0.520, 0.500), own.y);
        stuff = own.x < 0.42 ? a : own.x < 0.84 ? b : own.x < 0.93 ? c : d;
        if (what.x == CYPRESS)
            stuff = mix(vec3(0.014, 0.036, 0.022), vec3(0.050, 0.080, 0.034), own.y);
        stuff *= 0.75 + 0.5 * on_it.x;
        open_ = (0.16 + 0.84 * on_it.z * on_it.z) * (0.45 + 0.55 * smoothstep(0.35, 1.0, on_it.y));
        through = 0.55;
    } else if (what.y == BLADE) {
        stuff = mix(mix(vec3(0.045, 0.060, 0.022), vec3(0.150, 0.130, 0.050), own.y),
            vec3(0.250, 0.185, 0.085), on_it.y * own.y);
        open_ = 0.25 + 0.75 * on_it.y;
        through = 0.35;
    } else if (what.y == FLOWER) {
        stuff = own.y < 0.45 ? vec3(0.75, 0.70, 0.58)
            : own.y < 0.75   ? vec3(0.62, 0.36, 0.05)
                             : vec3(0.34, 0.16, 0.50);
        through = 0.3;
    } else {
        float round_ = on_it.x;
        float pixel = away * 0.0009;
        bool is_roof = what.y == ROOF;
        vec2 one;
        vec2 p = is_roof ? vec2(round_ * 0.10 * (1.15 - on_it.y), on_it.y * 0.022)
                         : vec2(round_ * 0.11, on_it.y * 0.01);
        vec2 size = is_roof ? vec2(0.0022, 0.0019) : vec2(0.0046, 0.0025);
        vec2 stone = laid(p, size, 0.0004 + pixel, one);
        float fine = 1.0 - smoothstep(0.25, 0.9, pixel / size.y);
        float tone = mix(0.5, chance(one), fine);
        float worn = cloudy(p * 420.0) * 0.6 + cloudy(p * 1300.0) * 0.4 * fine;
        float joint = mix(1.0, stone.x, fine);
        if (is_roof) {
            stuff = mix(vec3(0.110, 0.066, 0.054), vec3(0.270, 0.125, 0.074), tone)
                * (0.55 + 0.45 * mix(0.5, 1.0 - stone.y, fine)) * (0.5 + 0.8 * worn);
            stuff = mix(stuff, vec3(0.085, 0.100, 0.040),
                smoothstep(0.60, 0.80, cloudy(p * 260.0 + 7.0)) * 0.8); // moss
        } else {
            // Out of the same hills, but it has been standing in the rain.
            vec3 pale = mix(vec3(0.370, 0.285, 0.200), vec3(0.290, 0.260, 0.235), own.x);
            stuff = pale * (0.55 + 0.65 * tone) * (0.55 + 0.75 * worn) * (0.45 + 0.55 * joint);
            float damp = smoothstep(0.7, -0.4, on_it.y) * 0.7
                + 0.5 * smoothstep(0.62, 0.85, cloudy(p * vec2(300.0, 90.0) + 3.0));
            stuff = mix(stuff, vec3(0.065, 0.075, 0.035), clamp(damp, 0.0, 0.85));

            // Windows, deep in the wall, and not on every side.
            vec2 q = vec2(round_ * 4.0 + 0.5, what.x == HOUSE ? on_it.y / 2.5 : on_it.y / 2.4);
            vec2 which = floor(q);
            vec2 w = fract(q) - vec2(0.5, what.x == HOUSE ? 0.52 : 0.50);
            w.x += 0.16 * (chance(which + 11.0) - 0.5);
            vec2 half_ = what.x == HOUSE ? vec2(0.085, 0.17) : vec2(0.060, 0.19);
            float off = max(abs(w.x) - half_.x,
                w.y > half_.y * 0.4
                    ? length(vec2(w.x / half_.x, (w.y - half_.y * 0.4) / (half_.y * 0.7))) * 0.12
                        - 0.12
                    : -w.y - half_.y);
            bool has = chance(which + 5.0) < 0.62 && on_it.y > 0.25;
            if (has) {
                float soft = 0.02 + pixel * 30.0;
                stuff *=
                    mix(0.55, 1.0, smoothstep(0.0, 0.05, abs(off - 0.03))); // the frame of stone
                float in_ = smoothstep(soft, -soft, off);
                float lamp = chance(which + 23.0) < 0.75 ? 1.0 : 0.0;
                float cross_ = 1.0
                    - 0.75 * smoothstep(0.014 + pixel * 10.0, 0.004, min(abs(w.x), abs(w.y - 0.02)))
                        * fine;
                vec3 glow =
                    mix(vec3(1.5, 0.62, 0.15), vec3(1.9, 1.05, 0.38), smoothstep(-0.17, 0.12, w.y))
                    * (0.65 + 0.5 * chance(which + 31.0));
                stuff = mix(stuff, vec3(0.010), in_);
                lights = glow * in_ * lamp * cross_;
                lights += glow * lamp * 0.05 * exp(-max(off, 0.0) * 16.0) * (1.0 - in_);
            }
            open_ = 0.35 + 0.65 * smoothstep(0.0, 1.2, on_it.y);
        }
        // Every stone lies a little differently.
        normal = normalize(normal
            + 0.35 * fine * (vec3(chance(one + 1.0), chance(one + 2.0), chance(one + 3.0)) - 0.5)
            + 0.25 * (vec3(worn) - 0.5));
    }

    float facing_ = dot(normal, LAMP);
    float lit = max(facing_ * 0.85 + 0.15, 0.0) * mix(open_, 1.0, 0.25);
    float behind = through * pow(max(dot(ray, LAMP) * 0.5 + 0.5, 0.0), 2.0)
        + through * max(-facing_, 0.0) * 0.6;
    float carried = abs(dot(normal, ray)) * 0.44 / (0.10 + away * away);
    vec3 sky = vec3(0.055, 0.080, 0.125) * (0.5 + 0.5 * normal.y);
    colour.rgb = stuff * (sky * 1.3 * open_ + 1.15 * lit + carried * open_)
        + stuff * vec3(1.15, 1.05, 0.5) * behind * open_ + lights;
    colour.rgb *= exp(-0.14 * away) * smoothstep(FAR, FAR * 0.55, away);
    colour.a = 1.0;
}
