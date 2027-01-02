// The bed, as the others read it: 18 numbers a cell.
// 0 how high, 1 how much water, 2 how much soil in it, 3 how wet, 4 and 5 which way and how fast.

layout(set = BED_SET, binding = BED, std430) readonly buffer Bed { float bed[]; };
const int WIDE = 384;
const float CELL = 2.0 / 384.0;

float bed_of(ivec2 c, int what)
{
    ivec2 k = clamp(c, ivec2(0), ivec2(WIDE - 1));
    return bed[(k.y * WIDE + k.x) * 18 + what];
}

/** Between the cells as well, and without an edge where they meet. */
float bed_at(vec2 p, int what)
{
    vec2 q = (p * 0.5 + 0.5) * float(WIDE) - 0.5;
    ivec2 c = ivec2(floor(q));
    vec2 f = q - vec2(c);
    f = f * f * (3.0 - 2.0 * f);
    return mix(mix(bed_of(c, what), bed_of(c + ivec2(1, 0), what), f.x),
        mix(bed_of(c + ivec2(0, 1), what), bed_of(c + ivec2(1, 1), what), f.x), f.y);
}

float chance(uint n)
{
    n = (n ^ 61u) ^ (n >> 16u);
    n *= 9u;
    n ^= n >> 4u;
    n *= 0x27d4eb2du;
    n ^= n >> 15u;
    return float(n) / 4294967295.0;
}

float corner(ivec2 c) { return chance(uint(c.x + 4096) * 7919u + uint(c.y + 4096) * 104729u); }

float rough(vec2 p)
{
    ivec2 c = ivec2(floor(p));
    vec2 f = p - vec2(c);
    f = f * f * (3.0 - 2.0 * f);
    return mix(mix(corner(c), corner(c + ivec2(1, 0)), f.x),
        mix(corner(c + ivec2(0, 1)), corner(c + ivec2(1, 1)), f.x), f.y);
}
