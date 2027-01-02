// What the rule and the drawing both know: where a cell sits, and what it belongs to.
// The first rows are windows, 800 to a house: five to a side, and forty floors.
// Every twenty-four rows after them are a line under the streets, from one part of town to another.

const float TAU = 6.28318530718;
const uint SKIN = 1600u;             // rows of windows
const uvec2 PATCH = uvec2(256, 400); // every part of town has one line that leaves and one that arrives
const uvec2 PATCHES = uvec2(5, 4);
const uint STRANDS = 20u;
const uint THICK = 24u;              // rows in a line

const ivec2 HOUSE = ivec2(20, 40);   // cells behind the windows of one house
const ivec2 TOWN = ivec2(64, 40);    // houses, before the streets repeat

float chance(uint n)
{
    n = (n ^ 61u) ^ (n >> 16u);
    n *= 9u;
    n ^= n >> 4u;
    n *= 0x27d4eb2du;
    n ^= n >> 15u;
    return float(n) / 4294967295.0;
}

/** Where a cell is in town, with your hand in mind: ten houses are one of the steps it feels. */
vec3 on_the_map(vec2 cell)
{
    vec2 houses = cell / vec2(HOUSE) - vec2(TOWN) * 0.5;
    return vec3(houses.x, 0.0, houses.y) * 0.1;
}

vec3 seat(uvec2 cell, uint width) { return on_the_map(vec2(cell) + 0.5); }

/** Where in its part of town a line comes up. */
uvec2 root(uint patch_)
{
    uvec2 corner = uvec2(patch_ % PATCHES.x, patch_ / PATCHES.x) * PATCH;
    return corner + uvec2(50.0 + 156.0 * chance(patch_ + 900u), 80.0 + 240.0 * chance(patch_ + 1900u));
}

/** The part of town a line ends in, and the line that ends in a part of town. */
uint far_end(uint strand) { return (strand * 7u + 3u) % STRANDS; }
uint arriving(uint patch_) { return ((patch_ + STRANDS - 3u) * 3u) % STRANDS; }

/** A line, from 0 at one end to 1 at the other. It runs too deep for your hand. */
vec3 strand(uint s, float t, uint width, float breath)
{
    return mix(on_the_map(vec2(root(s))), on_the_map(vec2(root(far_end(s)))), t) - vec3(0.0, 1.0, 0.0);
}
