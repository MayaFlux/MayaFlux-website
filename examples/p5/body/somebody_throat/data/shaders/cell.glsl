// What the rule and the drawing both know: where a cell sits, and what it belongs to.
// The first rows are skin. Every twenty-four rows after them are a column, from a place on the skin to another.

const float TAU = 6.28318530718;
const uint SKIN = 800u;           // rows of skin
const uvec2 PATCH = uvec2(256, 200); // every patch of skin has one column that leaves and one that arrives
const uvec2 PATCHES = uvec2(5, 4);
const uint STRANDS = 20u;
const uint THICK = 24u;           // rows in a column

float chance(uint n)
{
    n = (n ^ 61u) ^ (n >> 16u);
    n *= 9u;
    n ^= n >> 4u;
    n *= 0x27d4eb2du;
    n ^= n >> 15u;
    return float(n) / 4294967295.0;
}

/** Which way a place on the skin lies from the middle. Every cell has the same piece of skin. */
vec3 direction(vec2 at, uint width)
{
    float around = at.x / float(width) * TAU;
    float up = 1.0 - 2.0 * at.y / float(SKIN);
    float out_ = sqrt(max(1.0 - up * up, 0.0));
    vec3 way = vec3(out_ * cos(around), up, out_ * sin(around));
    return vec3(way.x, way.y * 0.83 - way.z * 0.56, way.y * 0.56 + way.z * 0.83);
}

vec3 seat(uvec2 cell, uint width)
{
    uint i = cell.y * width + cell.x;
    return direction(vec2(cell) + vec2(chance(i * 2u), chance(i * 2u + 1u)), width);
}

/** The cell that lies that way, with the part of the way to the next one. */
vec2 cell_at(vec3 way, uint width)
{
    vec3 v = vec3(way.x, way.y * 0.83 + way.z * 0.56, way.z * 0.83 - way.y * 0.56);
    return vec2(fract(atan(v.z, v.x) / TAU) * float(width), (1.0 - clamp(v.y, -1.0, 1.0)) * 0.5 * float(SKIN));
}

/** Where in a patch its column is rooted. */
uvec2 root(uint patch_)
{
    uvec2 corner = uvec2(patch_ % PATCHES.x, patch_ / PATCHES.x) * PATCH;
    return corner + uvec2(50.0 + 156.0 * chance(patch_ + 900u), 40.0 + 120.0 * chance(patch_ + 1900u));
}

/** The patch a column ends in, and the column that ends in a patch. */
uint far_end(uint strand) { return (strand * 7u + 3u) % STRANDS; }
uint arriving(uint patch_) { return ((patch_ + STRANDS - 3u) * 3u) % STRANDS; }

/** The middle of a column, from 0 at one end to 1 at the other. They keep to the walls. */
vec3 strand(uint s, float t, uint width, float breath)
{
    vec3 from = direction(vec2(root(s)), width) * 0.83;
    vec3 to = direction(vec2(root(far_end(s))), width) * 0.83;
    vec3 stray = vec3(chance(s + 50u), chance(s + 250u), chance(s + 450u)) - 0.5;
    vec3 middle = normalize(from + to + stray * 0.9) * (0.58 + 0.02 * sin(breath));
    return mix(mix(from, middle, t), mix(middle, to, t), t);
}

/** The lie of the land: 0 in a furrow, and more the further one is from it. */
float lie(vec3 way, float time)
{
    vec3 q = way * 2.1 + vec3(0.0, time * 0.02, 1.7);
    q += 0.55 * sin(q.yzx * 1.9 + 0.7);
    q += 0.30 * sin(q.zxy * 3.7 + 2.1);
    return abs(dot(sin(q * 2.3), cos(q.zxy * 2.1)));
}

/** What grows where a cell knows you: terraces that follow the land, and beads along them. */
float ornament(vec3 way, float land)
{
    float terrace = smoothstep(-0.5, 0.5, sin(land * 30.0));
    float beads = dot(sin(way * 62.0), cos(way.yzx * 58.0)) / 3.0;
    float lines = 0.5 + 0.5 * sin(land * 210.0);
    return terrace + 0.6 * beads * beads * terrace + 0.10 * lines;
}

/** The place of the skin when it is whole. Where a cell knows you, it goes into detail. */
vec3 skin(vec3 way, float knows, float breath, float time)
{
    float land = lie(way, time);
    float height = smoothstep(0.0, 0.85, land) * mix(0.05, 0.16, knows);
    if (knows > 0.02)
        height += (land * 0.07 + ornament(way, land) * 0.028) * knows * knows;
    return way * (0.80 + height + 0.022 * sin(breath));
}
