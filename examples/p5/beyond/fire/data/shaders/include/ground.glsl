// The ground is wider than the air over it. In what the others read of it, 0 is life, 1 ash, 2 how warm it
// still is, and 3 how far the morning has come.

const int SIDE = 512;
const float REACH = 1.7; // from the middle to an edge

ivec2 cell_of(vec2 p) { return clamp(ivec2((p / REACH * 0.5 + 0.5) * float(SIDE)), ivec2(0), ivec2(SIDE - 1)); }
vec2 place_of(ivec2 c) { return ((vec2(c) + 0.5) / float(SIDE) * 2.0 - 1.0) * REACH; }

const vec3 MORNING = vec3(-0.80, 0.26, -0.54); // where its light comes from

/** How high a shoot gets here. Most places have none. */
float shoot(uint i);

float chance(uint n)
{
    n = (n ^ 61u) ^ (n >> 16u);
    n *= 9u;
    n ^= n >> 4u;
    n *= 0x27d4eb2du;
    n ^= n >> 15u;
    return float(n) / 4294967295.0;
}

float shoot(uint i)
{
    return step(chance(i * 23u), 0.30) * (0.016 + 0.100 * pow(chance(i * 11u), 3.0));
}
