#version 460
layout(local_size_x = 256) in;

// Draws whatever space says there is. Every point looks along its own line, and stays where it meets the skin.

layout(set = 0, binding = 0, std430) readonly buffer Cells { vec4 cells[]; };
layout(set = 0, binding = 1, std430) writeonly buffer Vertices { float vertices[]; };

layout(push_constant) uniform PC {
    uint width;
    uint height;
    float now;
    float down;  // pixels from top to bottom
    vec4 hand;   // on the skin, as the body knows it
    vec4 eye;    // where you are, and how much wider than high you see
    vec4 ahead;  // which way you look, and how wide
} pc;

//CELL
//FIELDS

const float FAR = 9.0;
const vec3 LAMP = normalize(vec3(-0.55, 0.65, 0.60));

/** Places that fill a square evenly, however many there are. */
vec2 even(uint n) { return vec2(uvec2(n * 3242174889u, n * 2447445414u)) / 4294967296.0; }

vec4 feels(vec3 way)
{
    vec2 at = cell_at(way, pc.width) - 0.5;
    ivec2 corner = ivec2(floor(at));
    vec2 part = at - vec2(corner);
    vec4 sum = vec4(0.0);
    for (int k = 0; k < 4; ++k) {
        ivec2 step_ = ivec2(k & 1, k >> 1);
        int column = (corner.x + step_.x + int(pc.width)) % int(pc.width);
        int row = clamp(corner.y + step_.y, 0, int(SKIN) - 1);
        vec2 share = mix(1.0 - part, part, vec2(step_));
        sum += cells[row * int(pc.width) + column] * share.x * share.y;
    }
    return sum;
}

/** How far out the skin is that way, with the hand on it. */
float reaches(vec3 way, vec4 cell)
{
    float knows = smoothstep(0.25, 0.95, cell.z);
    vec3 gap = way * 0.95 - pc.hand.xyz;
    return length(skin(way, knows, cell.w, when(way, pc.now))) + (knows > 0.02 ? exp(-9.0 * dot(gap, gap)) * knows * 0.07 : 0.0);
}

/** How far a place is from the skin. space says where the place is, as the body knows it. */
float off_it(vec3 place, out vec3 way, out vec4 cell)
{
    vec3 q = space(place);
    float out_ = length(q);
    way = q / max(out_, 0.0001);
    if (out_ > 1.26)
        return out_ - 1.21; // open air

    cell = feels(way);
    float knows = smoothstep(0.25, 0.95, cell.z);
    float highest = 0.875 + knows * (0.13 + 0.20 * knows);
    if (out_ > highest + 0.03)
        return out_ - highest;
    return out_ - reaches(way, cell);
}

/** The shade under what stands on the land, from the lamp and from being close. */
float shade(vec3 way, vec3 place)
{
    ivec2 near = ivec2(cell_at(way, pc.width)) / ivec2(8, 10);
    float light = 1.0;
    for (int k = 0; k < 25; ++k) {
        ivec2 one = near + ivec2(k % 5, k / 5) - 2;
        if (one.x < 0 || one.y < 0 || one.x >= THINGS.x || one.y >= THINGS.y)
            continue;
        int thing = one.y * THINGS.x + one.x;
        uvec2 at = stands_on(thing);
        float grown = grown_by(thing, cells[at.y * pc.width + at.x].z);
        if (grown <= 0.0)
            continue;
        vec3 there = direction(vec2(at) + 0.5, pc.width);
        if (there.z < 0.22)
            continue;
        int kind = kind_of(thing, there, smoothstep(0.0, 0.85, lie(there, pc.now)));
        if (kind == NOTHING)
            continue;
        float big = large(thing, kind) * grown;
        vec2 gap = place.xz - from_above(there);
        float high = (kind == TREE ? 0.050 : kind == CYPRESS ? 0.070 : kind == TOWER ? 0.100 : 0.030) * big;
        float wide = (kind == TREE ? 0.021 : kind == CYPRESS ? 0.008 : 0.015) * big;
        if (kind == UNDERGROWTH) {
            light *= 1.0 - 0.45 * exp(-dot(gap, gap) / (0.0011 * big * big));
            continue;
        }
        // Away from the lamp, as long as it is high.
        vec2 falls = -LAMP.xz / LAMP.y * high;
        float along = clamp(dot(gap, falls) / dot(falls, falls), 0.0, 1.0);
        float off = length(gap - falls * along);
        float round_ = kind == TREE ? wide * smoothstep(0.35, 1.0, along) + 0.003 : wide;
        float soft = 0.004 + 0.010 * along;
        light *= 1.0 - 0.72 * smoothstep(round_ + soft, round_ - soft, off);
        light *= 1.0 - 0.45 * exp(-dot(gap, gap) / (wide * wide * 1.8));
    }
    return light;
}

void main()
{
    uint i = gl_GlobalInvocationID.x;
    uint count = pc.width * pc.height;
    if (i >= count)
        return;

    vec2 wide = vec2(pc.eye.w, 1.0) * pc.ahead.w * 1.02;
    float unit = pc.down * 0.5 / pc.ahead.w; // pixels in one unit, one unit away
    float gap = sqrt(4.0 * wide.x * wide.y / float(count)) * unit;

    vec3 right = normalize(cross(pc.ahead.xyz, vec3(0.0, 1.0, 0.0)));
    vec2 at = wide * (2.0 * even(i) - 1.0);
    vec3 ray = normalize(pc.ahead.xyz + right * at.x + cross(right, pc.ahead.xyz) * at.y);

    // Walk until it has gone through the skin, and then close in on it.
    float away = 0.02;
    float off = 1.0;
    float before = away;
    float off_before = 1.0;
    vec3 way;
    vec4 cell = vec4(0.0);
    for (int k = 0; k < 84 && away < FAR; ++k) {
        off = off_it(pc.eye.xyz + ray * away, way, cell);
        if (off < 0.0005 * away)
            break;
        before = away;
        off_before = off;
        away += clamp(off * 0.8, 0.006 * away, 0.7);
    }
    bool lost = away >= FAR || off > 0.006 * away;
    for (int k = 0; k < 4 && off < 0.0 && !lost; ++k) {
        float part = k % 2 == 0 ? off_before / (off_before - off) : 0.5;
        float middle = mix(before, away, part);
        float there = off_it(pc.eye.xyz + ray * middle, way, cell);
        if (there < 0.0) {
            away = middle;
            off = there;
        } else {
            before = middle;
            off_before = there;
        }
    }
    vec3 place = pc.eye.xyz + ray * away;

    float knows = smoothstep(0.25, 0.95, cell.z);
    vec3 colour = vec3(0.0);
    vec3 normal = vec3(0.0, 1.0, 0.0);
    float size = clamp(gap * 1.9, 1.8, 6.0);
    if (!lost) {
        float e = max(away * 0.0012, 0.0006);
        vec3 w;
        vec4 c;
        float here = off_it(place, way, cell);
        normal = normalize(vec3(off_it(place + vec3(e, 0.0, 0.0), w, c), off_it(place + vec3(0.0, e, 0.0), w, c),
            off_it(place + vec3(0.0, 0.0, e), w, c)) - here + 1e-7);

        float land = lie(way, when(way, pc.now));
        float f = smoothstep(0.0, 0.85, land);
        float grown = knows > 0.02 ? ornament(way, land) * knows * knows : 0.0;
        vec3 furrow = mix(vec3(0.05, 0.07, 0.10), vec3(0.16, 0.01, 0.04), knows);
        vec3 ridge = mix(vec3(0.30, 0.35, 0.39), mix(vec3(0.44, 0.07, 0.08), vec3(0.86, 0.50, 0.24), grown), knows);
        vec3 stuff = mix(furrow, ridge, smoothstep(0.05, 0.9, f));

        // The lamp, and a small one that you carry.
        float lit = max(dot(normal, LAMP) * 0.85 + 0.15, 0.0);
        float carried = max(dot(normal, -ray), 0.0) * 0.44 / (0.10 + away * away);
        float shine_ = pow(max(dot(normal, normalize(LAMP - ray)), 0.0), 40.0);
        float edge = pow(1.0 - max(dot(normal, -ray), 0.0), 3.0);
        float light = cell.z > 0.48 ? shade(way, place) : 1.0;
        lit *= light;
        carried *= 0.4 + 0.6 * light;
        shine_ *= light;
        colour = stuff * (0.06 + 0.95 * lit + carried)
            + vec3(1.0, 0.86, 0.72) * shine_ * (0.10 + 0.40 * knows)
            + vec3(0.16, 0.26, 0.42) * edge * 0.5;
        // It goes out of sight before it ends.
        colour *= exp(-0.14 * away) * smoothstep(FAR, FAR * 0.55, away);
    }

    // Afraid, it is grains, and they go their own way.
    float fear = cell.x;
    vec3 astray = normalize(vec3(chance(i * 3u), chance(i * 3u + 1u), chance(i * 3u + 2u)) - 0.5);
    place += (astray * 0.55 + normal * 0.42) * fear * fear * (0.25 + 0.75 * chance(i * 5u));
    colour = mix(colour, vec3(0.66, 0.84, 1.0) * (0.35 + 0.65 * chance(i * 7u)) * exp(-0.14 * away), smoothstep(0.05, 0.7, fear));
    if (lost)
        place = vec3(0.0, 0.0, 1000.0);

    uint b = i * 18u;
    float point[18] = float[](place.x, place.y, place.z, colour.r, colour.g, colour.b, 1.0,
        max(size * mix(1.0, 0.8, min(fear * 2.0, 1.0)), 1.6), 0.0, 0.0,
        normal.x, normal.y, normal.z, 1.0, 0.0, 0.0, 1.0, 0.0);
    for (uint k = 0u; k < 18u; ++k)
        vertices[b + k] = point[k];
}
