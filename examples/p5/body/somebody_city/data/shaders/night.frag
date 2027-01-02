#version 460
#extension GL_GOOGLE_include_directive : enable
#include "cell.glsl"

// The city, looked at from wherever you are. One house is one unit wide, which is about twenty metres.

layout(set = 0, binding = 0) uniform View
{
    mat4 view;
    mat4 projection;
    mat4 geometry;
};
layout(set = 1, binding = 0, std430) readonly buffer Town { vec4 town[]; };
layout(set = 1, binding = 1, std430) readonly buffer Told
{
    vec4 told;
}; // now, and how wide a pixel is one unit away

layout(location = 0) in vec2 at;
layout(location = 0) out vec4 colour;

const float FLOOR = 0.14;
const float HIGHEST = 40.0 * FLOOR;
const float FAR = 74.0;
const vec3 MOON = normalize(vec3(-0.45, 0.50, -0.74));

float chance(ivec2 p, uint salt)
{
    return chance(uint(p.x + 4096) * 7919u + uint(p.y + 4096) * 104729u + salt * 15485863u);
}
ivec2 wrapped(ivec2 house) { return ((house + TOWN / 2) % TOWN + TOWN) % TOWN; }

/** The light of a house: how much, how much of it is for you, and how well it knows you. */
vec3 shines(ivec2 house)
{
    ivec2 h = wrapped(house);
    return town[TOWN.x * HOUSE.x * int(SKIN) + h.y * TOWN.x + h.x].xyz;
}

vec3 shines(vec2 p)
{
    vec2 q = p - 0.5;
    ivec2 c = ivec2(floor(q));
    vec2 f = smoothstep(0.0, 1.0, q - vec2(c));
    return mix(mix(shines(c), shines(c + ivec2(1, 0)), f.x),
        mix(shines(c + ivec2(0, 1)), shines(c + ivec2(1, 1)), f.x), f.y);
}

/** The air over a street, in the colour of the windows around it. */
vec3 glow(vec2 p)
{
    vec3 s = shines(p);
    return vec3(0.55, 0.62, 0.78) * max(s.x - s.y, 0.0) + vec3(1.60, 0.72, 0.24) * s.y;
}

struct House {
    vec3 low;
    vec3 high;
    int floors;
};

/** Every fourth street is wide, and the rest are alleys. */
House stands(ivec2 h)
{
    ivec2 q = ((h % 4) + 4) % 4;
    vec2 low =
        mix(vec2(0.05), vec2(0.30), equal(q, ivec2(0))) + 0.05 * vec2(chance(h, 1u), chance(h, 2u));
    vec2 high =
        mix(vec2(0.95), vec2(0.70), equal(q, ivec2(3))) - 0.05 * vec2(chance(h, 3u), chance(h, 4u));
    float middle = exp(-dot(vec2(h) - vec2(3.0, -2.0), vec2(h) - vec2(3.0, -2.0)) * 0.006);
    float tall = pow(chance(h, 5u), 1.8);
    int floors = int(mix(5.0 + 15.0 * tall, 11.0 + 29.0 * tall, middle));
    if (chance(h / 2, 6u) < 0.05)
        floors = 0; // a square
    return House(
        vec3(vec2(h) + low, 0.0).xzy, vec3(vec2(h) + high, float(floors) * FLOOR).xzy, floors);
}

float through(vec3 from, vec3 inverse_, vec3 low, vec3 high, out vec3 side)
{
    vec3 a = (low - from) * inverse_;
    vec3 b = (high - from) * inverse_;
    vec3 near = min(a, b);
    vec3 far = max(a, b);
    float in_ = max(near.x, max(near.y, near.z));
    float out_ = min(far.x, min(far.y, far.z));
    side = step(vec3(in_), near) * -sign(inverse_);
    return out_ > max(in_, 0.0) ? in_ : -1.0;
}

struct Hit {
    float away;
    vec3 side;
    ivec2 house;
    bool wall;
};

/** From street to street, until something stands in the way. */
Hit meets(vec3 from, vec3 ray, float far)
{
    Hit hit = Hit(far, vec3(0.0, 1.0, 0.0), ivec2(0), false);
    if (ray.y < 0.0)
        hit.away = min(far, -from.y / ray.y);
    vec3 inverse_ =
        1.0 / (abs(ray) + 1e-6) * mix(vec3(-1.0), vec3(1.0), greaterThanEqual(ray, vec3(0.0)));
    float begins =
        from.y > HIGHEST + 0.3 ? (ray.y < 0.0 ? (HIGHEST + 0.3 - from.y) * inverse_.y : far) : 0.0;
    if (begins >= hit.away)
        return hit;
    vec2 p = from.xz + ray.xz * begins;
    ivec2 house = ivec2(floor(p));
    ivec2 step_ = ivec2(mix(vec2(-1.0), vec2(1.0), greaterThanEqual(ray.xz, vec2(0.0))));
    vec2 every = abs(inverse_.xz);
    vec2 next = (vec2(house) + max(vec2(step_), 0.0) - from.xz) * inverse_.xz;
    for (int k = 0; k < 130; ++k) {
        House h = stands(house);
        vec3 side;
        if (h.floors > 0) {
            float t = through(from, inverse_, h.low, h.high, side);
            if (t > 0.0 && t < hit.away)
                hit = Hit(t, side, house, true);
            // What is on the roof.
            vec3 middle = mix(h.low, h.high,
                vec3(0.35 + 0.3 * chance(house, 8u), 1.0, 0.35 + 0.3 * chance(house, 9u)));
            vec3 half_ =
                vec3(0.07 + 0.08 * chance(house, 10u), 0.05 + 0.12 * chance(house, 11u), 0.10);
            t = through(from, inverse_, middle - half_ * vec3(1.0, 0.0, 1.0), middle + half_, side);
            if (t > 0.0 && t < hit.away)
                hit = Hit(t, side, house, true);
        }
        float leaves = min(next.x, next.y);
        if (leaves > hit.away || (ray.y > 0.0 && from.y + ray.y * leaves > HIGHEST + 0.3))
            break;
        if (next.x < next.y) {
            house.x += step_.x;
            next.x += every.x;
        } else {
            house.y += step_.y;
            next.y += every.y;
        }
    }
    return hit;
}

float joined(float a, float b, float soft)
{
    float h = max(soft - abs(a - b), 0.0) / soft;
    return min(a, b) - h * h * soft * 0.25;
}

/** Somebody, seen against their own light. A room is nearly three metres high, and they are not. */
float somebody(vec2 p, float breath, float who)
{
    p.y /= 0.90 + 0.14 * who;
    p.x += 0.010 * sin(breath * 0.31 + who * 40.0)
        * smoothstep(0.1, 0.5, p.y); // from one foot to the other
    float swell = 0.003 * sin(breath);
    vec2 q = vec2(abs(p.x), p.y);
    float head = (length((p - vec2(0.004, 0.562)) / vec2(0.036, 0.046)) - 1.0) * 0.038;
    if (who > 0.5)
        head = min(head, length((p - vec2(0.0, 0.545)) * vec2(1.0, 0.75)) - 0.043); // longer hair
    float neck = max(q.x - 0.017, abs(q.y - 0.50) - 0.04);
    float chest = length(vec2(max(q.x - 0.050 - swell, 0.0), max(q.y - 0.455, 0.0))) - 0.030;
    chest = max(chest, 0.33 - q.y);
    float hips = max(q.x - 0.056 - 0.020 * smoothstep(0.36, 0.46, q.y)
            - 0.012 * who * smoothstep(0.36, 0.20, q.y),
        q.y - 0.44);
    float arm = max(abs(q.x - 0.078 - 0.05 * (0.47 - q.y)) - 0.016, max(q.y - 0.462, 0.24 - q.y));
    return joined(joined(head, neck, 0.018), joined(joined(chest, hips, 0.02), arm, 0.012), 0.03);
}

/** What is behind a window. p is where you look in, and ray goes inwards. All rooms are one wide, one high, and deep. */
vec3 room(vec2 p, vec3 ray, uint cell, vec4 who, vec3 lamp, float blur)
{
    float a = chance(cell * 11u + 1u), b = chance(cell * 11u + 2u), c = chance(cell * 11u + 3u),
          e = chance(cell * 11u + 4u);
    float deep = 1.1 + 0.9 * a;
    vec3 to = vec3((mix(vec2(0.0), vec2(1.0), greaterThan(ray.xy, vec2(0.0))) - p)
            / (ray.xy + 1e-5 * sign(ray.xy) + 1e-7),
        deep / ray.z);
    float t = min(to.x, min(to.y, to.z));
    vec3 q = vec3(p, 0.0) + ray * t;

    vec3 paint = mix(vec3(0.75, 0.66, 0.54),
        mix(vec3(0.42, 0.55, 0.56), vec3(0.72, 0.38, 0.30), step(0.6, c)), step(0.45, b));
    vec3 stuff = paint;
    if (t == to.y)
        stuff = ray.y > 0.0 ? vec3(0.85)
                            : vec3(0.30, 0.19, 0.11) * (0.8 + 0.2 * step(0.5, fract(q.x * 6.0)));
    else if (t == to.z) {
        // Something on the far wall: a picture, or shelves.
        vec2 s = q.xy - vec2(0.3 + 0.4 * e, 0.60);
        if (e < 0.5) {
            vec2 k = abs(s) - vec2(0.10 + 0.08 * a, 0.10);
            stuff = mix(mix(vec3(0.15, 0.22, 0.35), vec3(0.8, 0.45, 0.2),
                            smoothstep(-0.1, 0.1, s.y + 0.1 * sin(s.x * 20.0 + b * 9.0))),
                stuff, step(0.0, max(k.x, k.y)));
        } else if (abs(s.x) < 0.24 && abs(s.y) < 0.26) {
            float shelf = fract((s.y + 0.26) * 5.77);
            uint book = uint((s.x + 0.3) * 46.0) + 97u * uint((s.y + 0.26) * 5.77) + cell;
            stuff = shelf < 0.1 ? vec3(0.22, 0.13, 0.08)
                : shelf < 0.5 + 0.35 * chance(book)
                ? 0.15 + 0.55 * vec3(chance(book + 1u), chance(book + 2u), chance(book + 3u))
                : paint * 0.35;
        }
        if (q.y < 0.34 && abs(q.x - 0.5) < 0.36)
            stuff = mix(vec3(0.35, 0.10, 0.10), vec3(0.12, 0.22, 0.24), step(0.5, c))
                * (0.7 + 0.3 * smoothstep(0.34, 0.28, q.y));
    }

    vec3 bulb = vec3(0.5 + 0.3 * (b - 0.5), 0.80, deep * 0.55);
    float off = length(bulb - q);
    vec3 seen = stuff * lamp * (0.05 + 0.22 / (0.22 + off * off * 2.6));
    // The lamp itself.
    float near = dot(bulb - vec3(p, 0.0), ray);
    vec3 past = vec3(p, 0.0) + ray * near - bulb;
    float shade = smoothstep(0.085, 0.075, length(past * vec3(1.0, 1.5, 1.0)));
    seen = mix(seen, lamp * 2.2, near < t ? shade : 0.0);

    // Somebody may be in. Where they know you, they have come to the window.
    if (chance(cell * 11u + 5u) < mix(0.26, 0.52, who.y)) {
        float d = mix(0.60, 0.22, who.y);
        vec2 s = p + ray.xy / ray.z * d - vec2(0.5 + 0.34 * (c - 0.5), 0.0);
        float edge_ = somebody(s, who.z, e);
        vec3 wears =
            mix(vec3(0.030, 0.016, 0.014), vec3(0.016, 0.018, 0.030), a) * lamp * (0.7 + 0.8 * s.y);
        seen = mix(seen, wears, smoothstep(0.003 + blur, -0.003 - blur, edge_));
    }

    // A curtain, partly drawn.
    float drawn =
        (chance(cell * 11u + 6u) < 0.18 ? 0.8 : 0.24) * (0.4 + 0.6 * e) * (1.0 - 0.5 * who.y);
    float edge = min(p.x, 1.0 - p.x);
    vec3 cloth = mix(vec3(0.85, 0.80, 0.70), vec3(0.75, 0.42, 0.30), step(0.7, a)) * lamp
        * (0.15 + 0.06 * sin(p.x * 70.0 + 2.0 * sin(p.x * 23.0)));
    return mix(seen, cloth, smoothstep(drawn + 0.01 + blur, drawn - blur, edge) * 0.92);
}

vec3 lamp_of(uint cell, float knows)
{
    float k = chance(cell * 11u + 7u);
    vec3 other = k < 0.45 ? vec3(0.95, 0.72, 0.42)
        : k < 0.85        ? vec3(0.62, 0.78, 0.92)
                          : vec3(0.28, 0.46, 1.0);
    return mix(
        other * 0.62, mix(vec3(2.0, 1.02, 0.38), vec3(1.7, 1.15, 0.62), fract(k * 7.0)), knows);
}

/** The side of a house: its wall, and a window into every room. */
vec3 facade(vec3 p, vec3 ray, Hit hit, float pixel, bool plain)
{
    House h = stands(hit.house);
    vec3 moon = vec3(0.012, 0.018, 0.032) * (0.35 + max(dot(hit.side, MOON), 0.0));
    vec3 below = glow(p.xz + hit.side.xz * 0.35) * exp(-p.y * 0.55);
    vec3 stone = mix(vec3(0.30, 0.29, 0.30), vec3(0.42, 0.33, 0.28), chance(hit.house, 12u))
        * (0.6 + 0.6 * chance(hit.house, 13u));
    if (hit.side.y > 0.5 || p.y > h.high.y) {
        // The tallest carry a red lamp.
        vec2 off = p.xz - 0.5 * (h.low.xz + h.high.xz);
        float red = h.floors > 26 ? exp(-dot(off, off) / (0.0006 + pixel * pixel))
                * (0.5 + 0.5 * sin(told.x * 2.0 + float(hit.house.x)))
                                  : 0.0;
        return stone * (moon * 1.4 + glow(p.xz) * 0.05) + vec3(3.5, 0.12, 0.06) * red;
    }

    bool along_x = abs(hit.side.z) > 0.5;
    float u =
        along_x ? (p.x - h.low.x) / (h.high.x - h.low.x) : (p.z - h.low.z) / (h.high.z - h.low.z);
    bool turned = along_x ? hit.side.z < 0.0 : hit.side.x > 0.0;
    u = turned ? 1.0 - u : u;
    int face = along_x ? (hit.side.z > 0.0 ? 0 : 2) : (hit.side.x > 0.0 ? 1 : 3);

    vec2 grid = vec2(clamp(u, 0.0, 0.99999) * 5.0, p.y / FLOOR);
    ivec2 one = ivec2(grid);
    vec2 q = fract(grid);
    ivec2 corner = wrapped(hit.house) * HOUSE;
    uint cell = uint((corner.y + one.y) * TOWN.x * HOUSE.x + corner.x + face * 5 + one.x);
    vec4 who = town[cell];

    // The frame: every house has its own kind of window.
    float kind = chance(hit.house, 14u);
    vec2 half_ = mix(vec2(0.28, 0.30), vec2(0.47, 0.34), kind);
    if (kind > 0.38 && kind < 0.55)
        half_ = vec2(0.34, 0.44); // from floor to ceiling
    vec2 wide = vec2(pixel / 0.16, pixel / FLOOR) / max(abs(dot(ray, hit.side)), 0.15);
    vec2 in_ = smoothstep(half_ + wide * 0.6 + 0.005, half_ - wide * 0.6, abs(q - vec2(0.5, 0.53)));
    float open_ = in_.x * in_.y;
    float bar = smoothstep(0.010 + wide.x, 0.0, abs(q.x - 0.5)) * step(kind, 0.6);
    open_ *= 1.0 - bar * 0.9;

    float relief = 0.75 + 0.25 * smoothstep(0.02, 0.05, q.y)
        - 0.25 * smoothstep(0.03, 0.0, abs(q.y - 0.16)) * step(0.4, kind);
    vec3 wall = stone * relief * (moon + below * 0.34);
    // The light of a window falls on its own sill.
    vec3 lamp = lamp_of(cell, who.y) * who.x;
    vec2 rim = smoothstep(vec2(0.0), vec2(0.06), 0.5 - abs(q - 0.5));
    wall += stone * lamp * 0.10 * rim.x * rim.y * exp(-6.0 * max(abs(q.x - 0.5) - half_.x, 0.0))
        * exp(-9.0 * max(abs(q.y - 0.53) - half_.y, 0.0));

    vec3 right =
        along_x ? vec3(turned ? -1.0 : 1.0, 0.0, 0.0) : vec3(0.0, 0.0, turned ? -1.0 : 1.0);
    float across = (along_x ? h.high.x - h.low.x : h.high.z - h.low.z) / 5.0;
    vec3 inward =
        vec3(dot(ray, right) / across, ray.y / FLOOR, max(-dot(ray, hit.side), 1e-3) / FLOOR);
    vec3 inside = vec3(0.0);
    if (who.x > 0.01) {
        float close = 1.0 - smoothstep(0.10, 0.45, max(wide.x, wide.y));
        inside = lamp * 0.24;
        if (close > 0.0 && !plain)
            inside = mix(inside,
                room(q, normalize(inward), cell, vec4(1.0, who.yzw), lamp, wide.y * 0.5), close);
    }

    // And the pane, with the sky in it.
    float edge = pow(1.0 - max(-dot(ray, hit.side), 0.0), 4.0);
    vec3 pane = vec3(0.0030, 0.0045, 0.0085) + vec3(0.018, 0.026, 0.045) * edge + below * 0.04;
    vec3 seen = mix(wall, inside + pane, open_);

    // Far off there are several windows to a pixel.
    vec3 all = shines(hit.house);
    vec3 mean = wall * 0.6
        + 0.42 * 0.26
            * (vec3(0.42, 0.46, 0.50) * max(all.x - all.y, 0.0) + vec3(1.9, 1.02, 0.42) * all.y);
    return mix(seen, mean, smoothstep(0.45, 1.3, max(wide.x, wide.y)) * 0.75);
}

/** Those who are still out, on the wide streets. */
vec3 traffic(vec2 p, float pixel)
{
    vec3 sum = vec3(0.0);
    for (int k = 0; k < 2; ++k) {
        vec2 q = k == 0 ? p : p.yx;
        float street = round(q.y / 4.0) * 4.0;
        float side = q.y - street;
        if (abs(side) > 0.26)
            continue;
        float way = side > 0.0 ? 1.0 : -1.0;
        float lane = abs(side) - 0.12;
        float along = q.x - way * told.x * 0.9 + 31.0 * street * float(k + 1);
        float car = floor(along / 1.7);
        if (chance(ivec2(car, street * way), 21u + uint(k)) > 0.5)
            continue;
        float d = along - (car + 0.5) * 1.7;
        float soft = 0.010 + pixel;
        float lights = exp(-pow(abs(abs(lane) - 0.022) / soft, 2.0));
        sum += vec3(3.2, 2.9, 2.3) * lights * exp(-pow((d * way - 0.05) / soft, 2.0)) * 0.9;
        sum += vec3(2.6, 0.12, 0.05) * lights * exp(-pow((d * way + 0.05) / soft, 2.0));
        float ahead = d * way - 0.06;
        sum += vec3(0.55, 0.50, 0.40) * step(0.0, ahead) * exp(-ahead * 7.0)
            * exp(-lane * lane * 500.0);
    }
    return sum;
}

vec3 sky(vec3 ray, float hidden)
{
    vec3 night = mix(
        vec3(0.0050, 0.0078, 0.0165), vec3(0.0010, 0.0016, 0.0045), smoothstep(0.0, 0.6, ray.y));
    // The band of stars that a lit city never sees.
    vec3 pole = normalize(vec3(0.55, 0.52, 0.65));
    float off = dot(ray, pole);
    vec3 q = ray * 7.0;
    float cloud = sin(q.x + 1.7 * sin(q.y * 1.3)) * sin(q.z * 1.4 + sin(q.x * 2.1))
        + 0.5 * sin(q.y * 4.3 + 2.0 * sin(q.z * 3.1));
    float band = exp(-off * off * 22.0) * (0.55 + 0.30 * cloud);
    float dust = exp(-pow(off * 9.0 + 0.5 * cloud, 2.0));
    vec3 stars = vec3(0.026, 0.028, 0.040) * band * (1.0 - 0.7 * dust);
    for (int k = 0; k < 2; ++k) {
        float fine = k == 0 ? 90.0 : 210.0;
        vec3 a = abs(ray);
        vec2 f = a.y > a.x && a.y > a.z ? ray.xz / a.y
            : a.x > a.z                 ? ray.yz / a.x + 3.0
                                        : ray.xy / a.z + 7.0;
        vec2 g = f * fine;
        ivec2 c = ivec2(floor(g));
        float bright = chance(c, 31u + uint(k));
        vec2 s = fract(g) - 0.5 - 0.6 * (vec2(chance(c, 33u), chance(c, 34u)) - 0.5);
        float one = pow(max(bright - (k == 0 ? 0.92 : 0.86 - 0.22 * band), 0.0) * 6.0, 2.0);
        float size = max(fine * told.y * 1.1, 0.05);
        stars += mix(vec3(0.7, 0.8, 1.2), vec3(1.2, 0.95, 0.7), chance(c, 35u)) * one
            * exp(-dot(s, s) / (size * size)) * (k == 0 ? 1.5 : 0.7);
    }
    return night + stars * hidden * smoothstep(0.0, 0.12, ray.y);
}

void main()
{
    mat4 back_ = inverse(view);
    vec3 from = back_[3].xyz;
    vec3 ray =
        normalize(mat3(back_) * vec3(at.x / projection[0][0], at.y / projection[1][1], -1.0));
    float grain = chance(uvec2(gl_FragCoord.xy).x * 1973u + uvec2(gl_FragCoord.xy).y * 9277u);

    Hit hit = meets(from, ray, FAR);
    vec3 p = from + ray * hit.away;

    // The air between: it is as bright as the windows it hangs between.
    vec3 air = vec3(0.0);
    float reach = min(hit.away, 46.0);
    for (int k = 0; k < 14; ++k) {
        float part = (float(k) + grain) / 14.0;
        float t = reach * part * part;
        vec3 q = from + ray * t;
        air += glow(q.xz) * exp(-max(q.y, 0.0) * 0.30 - t * 0.030) * reach * 2.0 * part / 14.0;
    }
    air *= 0.0100;

    if (hit.away >= FAR * 0.999) {
        colour.rgb = sky(ray, exp(-95.0 * dot(air, vec3(0.33))));
    } else {
        float pixel = hit.away * told.y;
        if (hit.wall) {
            colour.rgb = facade(p, ray, hit, pixel, false);
        } else {
            // The street, still wet.
            vec2 q = p.xz;
            float wet = smoothstep(
                -0.3, 0.7, sin(q.x * 5.1 + 2.0 * sin(q.y * 3.3)) * sin(q.y * 4.7 + sin(q.x * 2.9)));
            colour.rgb = vec3(0.10, 0.10, 0.11) * (vec3(0.012, 0.018, 0.032) + glow(q) * 1.0)
                + traffic(q, pixel);
            vec3 uneven = vec3(0.012 * sin(q.x * 60.0 + 3.0 * sin(q.y * 41.0)), 0.0,
                0.012 * sin(q.y * 67.0 + 3.0 * sin(q.x * 37.0)));
            vec3 up = normalize(reflect(ray, vec3(0.0, 1.0, 0.0)) + uneven * mix(2.2, 0.6, wet));
            Hit there = meets(p + vec3(0.0, 0.001, 0.0), up, 14.0);
            float mirror = mix(0.05, 0.90, pow(1.0 - max(up.y, 0.0), 4.0)) * mix(0.45, 1.0, wet);
            vec3 seen = there.wall ? facade(p + up * there.away, up, there,
                                         (hit.away + there.away) * told.y * 2.0, true)
                                   : vec3(0.002, 0.003, 0.007);
            colour.rgb += seen * mirror;
        }
        float clear = exp(-hit.away * 0.022);
        colour.rgb = mix(vec3(0.0035, 0.0052, 0.0110), colour.rgb, clear);
    }
    colour.rgb += air;

    colour.rgb *= 1.55;
    colour.rgb =
        colour.rgb * (2.51 * colour.rgb + 0.03) / (colour.rgb * (2.43 * colour.rgb + 0.59) + 0.14);
    colour = vec4(colour.rgb + (grain - 0.5) / 400.0, 1.0);
}
