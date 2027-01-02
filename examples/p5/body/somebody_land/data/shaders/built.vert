#version 460
#extension GL_GOOGLE_include_directive : enable
#include "cell.glsl"
#include "things.glsl"

// What is built on the land: 480 triangles for each thing. To a tree they are bark and single leaves,
// to a house its stones and shingles. A fright takes them off one by one, and they go back the same way.

layout(set = 0, binding = 0) uniform View
{
    mat4 view;
    mat4 projection;
    mat4 geometry;
};
layout(set = 0, binding = 1, std430) readonly buffer Cells { vec4 cells[]; };
layout(set = 1, binding = 0, std430) readonly buffer Told { vec4 told; }; // your hand, and now

layout(location = 0) out vec3 place;
layout(location = 1) out vec3 facing;
layout(location = 2) out vec3 on_it; // along it, up it, and how deep inside
layout(location = 3) flat out ivec2 what; // the kind of thing, and the kind of part
layout(location = 4) flat out vec2 own; // of the thing, and of the part

const uint WIDTH = 1280u;
const int TRIANGLES = 480;
const int BARK = 0, LEAF = 1, BLADE = 2, FLOWER = 3, WALL = 4, ROOF = 5;

vec3 any(uint seed) { return vec3(chance(seed), chance(seed + 1u), chance(seed + 2u)); }
vec3 any_way(uint seed)
{
    float up = 2.0 * chance(seed) - 1.0, a = TAU * chance(seed + 1u);
    return vec3(sqrt(max(1.0 - up * up, 0.0)) * vec2(cos(a), sin(a)), up).xzy;
}

vec3 turned(vec3 p, vec3 axis, float a)
{
    return mix(axis * dot(axis, p), p, cos(a)) + cross(axis, p) * sin(a);
}

/** How high the land is at a place. */
float ground(vec2 p)
{
    vec3 way = normalize(vec3(p.x, -p.y, 1.6));
    uvec2 at = uvec2(cell_at(way, WIDTH));
    vec4 cell = cells[min(at.y, SKIN - 1u) * WIDTH + min(at.x, WIDTH - 1u)];
    float known = smoothstep(0.25, 0.95, cell.z);
    vec3 gap = way * 0.95 - told.xyz;
    return length(skin(way, known, cell.w, told.w)) + exp(-9.0 * dot(gap, gap)) * known * 0.07
        - 1.9;
}

/** A trunk is never straight. */
vec3 trunk(float h, float high, uint seed)
{
    vec2 bend = vec2(chance(seed + 11u), chance(seed + 12u)) - 0.5;
    return vec3(bend.x * h * h * 0.5 + 0.05 * sin(h * 7.0 + 9.0 * bend.y), h,
               bend.y * h * h * 0.5 + 0.05 * cos(h * 6.0 + 9.0 * bend.x) - 0.05)
        * high;
}

vec3 tube(vec3 from, vec3 to, float a, float part, float thick, out vec3 out_)
{
    vec3 on = normalize(to - from);
    vec3 side = normalize(cross(on, abs(on.y) < 0.9 ? vec3(0.0, 1.0, 0.0) : vec3(1.0, 0.0, 0.0)));
    out_ = side * cos(a) + cross(on, side) * sin(a);
    return mix(from, to, part) + out_ * thick;
}

/** The middle of one of the eight clouds of leaves that make a crown. */
vec3 cloud(int k, float high, uint seed)
{
    float a = float(k) * 2.4 + TAU * chance(seed + 20u);
    float out_ = (k == 0 ? 0.0 : 0.20 + 0.16 * chance(seed + 21u + uint(k))) * high;
    float up = (0.92 - 0.055 * float(k) + 0.10 * (chance(seed + 31u + uint(k)) - 0.5)) * high;
    return vec3(cos(a) * out_, up, sin(a) * out_) + trunk(0.5, high, seed) * vec3(1.0, 0.0, 1.0);
}

/** A wall laid by hand: nearly square, nearly upright. u goes round, and v goes up. */
vec3 wall(int kind, vec2 uv, uint seed, out float round_)
{
    float own_ = chance(seed + 1u);
    float a = uv.x * TAU;
    vec2 d = vec2(cos(a), sin(a));
    float square = 1.0 / pow(pow(abs(d.x), 14.0) + pow(abs(d.y), 14.0), 1.0 / 14.0);
    float r, y;
    if (kind == HOUSE) {
        r = 0.0155 * (1.0 - 0.10 * uv.y);
        y = mix(-0.032, 0.021 + 0.006 * own_, uv.y);
        d *= vec2(1.0, 0.68 + 0.2 * own_);
    } else {
        // Wider at the foot, and wider again where the watch stands.
        r = 0.0125
            * (1.0 - 0.30 * uv.y + 0.30 * exp(-uv.y * 9.0) + 0.22 * smoothstep(0.80, 0.86, uv.y));
        y = mix(-0.036, 0.085 + 0.045 * own_, uv.y);
    }
    round_ = a;
    vec3 p = vec3(d.x * square * r, y, d.y * square * r);
    vec3 q = p * 210.0 + own_ * 40.0;
    p += 0.0004
        * vec3(
            sin(q.y + 2.0 * sin(q.z)), 0.7 * sin(q.x * 0.8 + q.z), sin(q.y * 1.3 + 2.0 * sin(q.x)));
    p.xz += (vec2(chance(seed + 13u), chance(seed + 14u)) - 0.5) * 0.10 * max(y, 0.0);
    return p;
}

vec3 roof(int kind, vec2 uv, uint seed, out float round_)
{
    vec3 top = wall(kind, vec2(uv.x, 1.0), seed, round_);
    vec3 middle = vec3(0.0);
    for (int k = 0; k < 4; ++k) {
        float unused;
        middle += wall(kind, vec2(float(k) * 0.25, 1.0), seed, unused) * 0.25;
    }
    float high = kind == HOUSE ? 0.018 : 0.034;
    float in_ = uv.y;
    vec3 p = mix(middle + (top - middle) * vec3(1.32, 1.0, 1.32), middle, in_);
    p.y += high * (kind == HOUSE ? in_ - 0.10 * sin(in_ * 3.14159) : pow(in_, 1.25))
        - 0.0035; // it sags
    return p;
}

void main()
{
    int thing = gl_VertexIndex / (TRIANGLES * 3);
    int triangle = (gl_VertexIndex / 3) % TRIANGLES;
    int c = gl_VertexIndex % 3;
    uint seed = uint(thing) * 31u;
    gl_Position = vec4(2.0, 2.0, 2.0, 1.0);

    uvec2 me = stands_on(thing);
    vec4 cell = cells[me.y * WIDTH + me.x];
    float grown = grown_by(thing, cell.z);
    if (grown <= 0.0)
        return;
    vec3 way = direction(vec2(me) + 0.5, WIDTH);
    if (way.z < 0.22)
        return;
    int kind = kind_of(thing, way, smoothstep(0.0, 0.85, lie(way, told.w)));
    if (kind == NOTHING)
        return;

    vec2 foot = from_above(way);
    float big = large(thing, kind);
    uint mine = seed * 7u + uint(triangle) * 101u;
    own = vec2(chance(seed + 1u), chance(mine));
    vec3 p = vec3(0.0), core = vec3(0.0), normal = vec3(0.0, 1.0, 0.0);
    float base = 0.0;
    int part = BARK;
    bool loose = true;
    on_it = vec3(0.0);

    if (kind == TREE || kind == CYPRESS) {
        float high = (kind == TREE ? 0.066 : 0.082) * big * mix(0.25, 1.0, grown);
        int bark = kind == TREE ? 72 : 18;
        if (triangle < bark) {
            // The trunk in three lengths, and then the branches.
            int quad = triangle / 2;
            bool stem = kind == CYPRESS || quad < 18;
            vec2 uv = vec2[](vec2(0, 0), vec2(1, 0), vec2(1, 1), vec2(0, 0), vec2(1, 1),
                vec2(0, 1))[(triangle % 2) * 3 + c];
            float side = (float(quad % (stem ? 6 : 3)) + uv.x) / (stem ? 6.0 : 3.0) * TAU;
            vec3 from, to;
            vec2 thick;
            if (stem) {
                int k = kind == CYPRESS ? quad % 2 : quad / 6;
                from = trunk(float(k) * 0.22 - 0.08, high, seed);
                to = trunk(float(k + 1) * 0.22 - 0.08, high, seed);
                thick = vec2(0.060 - 0.014 * float(k), 0.046 - 0.014 * float(k)) * high
                    * (k == 0 ? vec2(1.5, 1.0) : vec2(1.0));
            } else {
                int k = (quad - 18) / 3;
                from = trunk(0.34 + 0.04 * float(k), high, seed);
                to = mix(from, cloud(k + 1, high, seed), 0.9);
                thick = vec2(0.020, 0.006) * high;
            }
            p = tube(from, to, side, uv.y, mix(thick.x, thick.y, uv.y), normal);
            on_it = vec3(side, p.y / high, 0.0);
            loose = false;
        } else {
            part = LEAF;
            if (own.y > grown * 1.1)
                return;
            vec3 out_ = any_way(mine + 3u);
            float deep = pow(chance(mine + 5u), 0.45);
            vec3 long_;
            if (kind == TREE) {
                int k = triangle % 8;
                vec3 middle = cloud(k, high, seed);
                out_.y = out_.y * 0.9 + 0.15;
                core = middle + out_ * deep * high * (0.19 + 0.05 * chance(seed + uint(k)));
                normal = normalize(mix(out_, normalize(core - vec3(0.0, high * 0.62, 0.0)), 0.5));
                long_ = normalize(any_way(mine + 7u) + out_ * 0.8 - vec3(0.0, 0.5, 0.0));
            } else {
                float h = chance(mine + 6u);
                float wide = 0.125 * pow(sin(3.14159 * pow(h * 0.94 + 0.05, 0.62)), 0.8) * high;
                out_ = normalize(vec3(out_.x, 0.0, out_.z) + 1e-4);
                core = vec3(0.0, high * (0.10 + 0.92 * h), 0.0) + out_ * wide * deep;
                normal = normalize(out_ + vec3(0.0, 0.35, 0.0));
                long_ = normalize(vec3(0.0, 1.0, 0.0) + out_ * 0.5 + 0.4 * any_way(mine + 7u));
            }
            core += out_ * 0.0006 * sin(cell.w) * (1.0 + deep); // they breathe with the land
            vec3 across = normalize(cross(long_, normal + 0.3 * any_way(mine + 9u)));
            float leaf =
                (0.0028 + 0.0022 * chance(mine + 10u)) * (kind == TREE ? 1.15 : 1.0) * sqrt(big);
            p = core + (c == 0 ? -across * 0.42 : c == 1 ? across * 0.42 : long_ * 1.25) * leaf;
            on_it = vec3(c == 2 ? 1.0 : 0.0, core.y / high, deep);
        }
    } else if (kind == UNDERGROWTH) {
        // Blades, ferns and a few flowers, each rooted where it stands.
        part = BLADE;
        if (own.y > grown * 1.1)
            return;
        float a = TAU * chance(mine + 3u);
        vec2 root_ = vec2(cos(a), sin(a)) * 0.040 * sqrt(chance(mine + 4u)) * big;
        base = ground(foot + root_) - ground(foot);
        float high = mix(0.0035, 0.0125, pow(chance(mine + 5u), 2.0)) * big;
        float bend = TAU * chance(mine + 6u);
        vec3 tip = vec3(cos(bend), 0.0, sin(bend)) * high * (0.25 + 0.5 * chance(mine + 7u))
            + vec3(0.0008 * sin(told.w * 1.7 + 60.0 * (foot.x + root_.x)), high, 0.0);
        vec3 across = vec3(-sin(bend), 0.0, cos(bend)) * 0.0011;
        core = vec3(root_.x, base, root_.y);
        if (triangle % 11 == 0) {
            part = FLOWER;
            core += tip;
            p = core + any_way(mine + 11u) * 0.0010
                + (c == 0 ? across
                          : c == 1 ? -across
                                   : vec3(0.0, 0.0018, 0.0))
                    * 1.1;
        } else
            p = core + (c == 0 ? across : c == 1 ? -across : tip);
        normal = normalize(vec3(cos(bend) * 0.4, 1.0, sin(bend) * 0.4));
        on_it = vec3(c == 2 ? 1.0 : 0.0, c == 2 ? 1.0 : 0.0, 0.0);
    } else {
        // Sixteen stones round, so that there is one at every corner, and fifteen courses.
        int quad = triangle / 2;
        int courses = kind == HOUSE ? 9 : 11;
        int course = quad / 16;
        bool is_roof = course >= courses;
        part = is_roof ? ROOF : WALL;
        // It is built from below.
        if (float(course) > grown * 15.5)
            return;
        vec2 uv = vec2[](vec2(0, 0), vec2(1, 0), vec2(1, 1), vec2(0, 0), vec2(1, 1),
            vec2(0, 1))[(triangle % 2) * 3 + c];
        vec2 size = vec2(1.0 / 16.0, 1.0 / float(is_roof ? 15 - courses : courses));
        vec2 from = vec2(float(quad % 16), float(is_roof ? course - courses : course));
        mine = seed * 7u + uint(quad) * 101u;
        vec2 at = (from + uv) * size;
        vec2 e = vec2(0.012, 0.02);
        vec3 ahead, above;
        float round_, unused;
        if (is_roof) {
            p = roof(kind, at, seed, round_);
            core = roof(kind, (from + 0.5) * size, seed, unused);
            ahead = roof(kind, at + vec2(e.x, 0.0), seed, unused);
            above = roof(kind, vec2(at.x, min(at.y, 0.9) + e.y), seed, unused)
                - roof(kind, vec2(at.x, min(at.y, 0.9)), seed, unused);
        } else {
            p = wall(kind, at, seed, round_);
            core = wall(kind, (from + 0.5) * size, seed, unused);
            ahead = wall(kind, at + vec2(e.x, 0.0), seed, unused);
            above = wall(kind, at + vec2(0.0, e.y), seed, unused) - p;
        }
        normal = at.y > 0.97 && is_roof ? vec3(0.0, 1.0, 0.0) : normalize(cross(above, ahead - p));
        on_it = vec3(at.x, is_roof ? at.y : p.y / 0.01, 0.0);
        p *= big;
        core *= big;
        float a = TAU * chance(seed + 6u);
        p = turned(p, vec3(0.0, 1.0, 0.0), a);
        core = turned(core, vec3(0.0, 1.0, 0.0), a);
        normal = turned(normal, vec3(0.0, 1.0, 0.0), a);
    }

    // How long ago it was afraid. Every leaf and every stone goes in its own time, and finds its way back.
    if (loose) {
        float since = -log(max(cell.y, 1e-7));
        bool stone = kind >= HOUSE;
        float when_ = chance(mine + 21u);
        float back_ =
            stone ? 2.6 + 2.6 * clamp(core.y / 0.12, 0.0, 1.0) + 0.5 * when_ : 2.4 + 3.0 * when_;
        float gone = smoothstep(0.0, 0.9, since - 0.5 * when_ + 0.05)
            * (1.0 - smoothstep(back_, back_ + 0.9, since));
        if (gone > 0.0) {
            vec3 astray = any(mine + 22u) - 0.5;
            vec3 lies = vec3(core.x * 1.6 + astray.x * (stone ? 0.060 : 0.085), 0.0,
                core.z * 1.6 + astray.z * (stone ? 0.060 : 0.085));
            lies.y = ground(foot + lies.xz) - ground(foot) + 0.0012;
            vec3 to = mix(core, lies, gone)
                + vec3(0.0, sin(gone * 3.14159) * (0.012 + 0.030 * when_), 0.0);
            vec3 axis = normalize(astray + vec3(0.01, 0.3, 0.02));
            p = to + turned(p - core, axis, gone * (5.0 + 6.0 * when_));
            normal = turned(normal, axis, gone * (5.0 + 6.0 * when_));
        }
    }

    place = vec3(foot.x, ground(foot), foot.y) + p;
    facing = normal;
    what = ivec2(kind, part);
    gl_Position = projection * view * vec4(place, 1.0);
}
