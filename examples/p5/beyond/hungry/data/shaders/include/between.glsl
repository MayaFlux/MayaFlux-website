// What every body can know of the others. A file that includes this says where the two buffers are.

layout(set = 0, binding = TOLD, std430) readonly buffer Told { vec4 told[]; };
layout(set = 0, binding = BETWEEN, std430) buffer Between { uint between[]; };

const uint SIDE = 768u;                  // grains along the ground
const uint LANDS = 384u;                 // places along it where a seed can land
const uvec3 AIR = uvec3(96u, 48u, 96u);  // cells of air over it
const uint WEIGHS = LANDS * LANDS;       // after when a seed last landed: how many fly in each cell of air
const uint WARMTH = WEIGHS + AIR.x * AIR.y * AIR.z; // then how warm the air is on the ground
const uint BREEZE = WARMTH + AIR.x * AIR.z;         // and how fast
const uint EATEN = BREEZE + AIR.x * AIR.z;          // and how many seeds each of the hungry has had

float now() { return told[0].x; }
float passed() { return told[0].y; }
bool first() { return told[0].z > 0.5; }
vec4 hand() { return told[1]; }
vec3 eye() { return told[13].xyz; }
vec3 eye_goes() { return told[14].xyz; }
uint picture() { return uint(now() * 30.0 + 0.5); }

const int GROUND = 0;
const int AIR_ = 1;
const int SWARM = 2;
const int MEMORY = 3;
const int HUNGRY = 4;

/** Whether a thread runs from one body to another: 0 or 1. */
float tied(int from, int to) { return told[2 + 2 * from + to / 4][to % 4]; }

layout(set = 0, binding = REMEMBERED, std430) readonly buffer Remembered { float remembered[]; };

float chance(uint n)
{
    n = (n ^ 61u) ^ (n >> 16u);
    n *= 9u;
    n ^= n >> 4u;
    n *= 0x27d4eb2du;
    n ^= n >> 15u;
    return float(n) / 4294967295.0;
}

/** How high the bare ground is. */
float lie(vec2 p)
{
    return 0.050 + 0.028 * sin(p.x * 3.1 + 1.2 * sin(p.y * 2.3)) + 0.018 * sin(p.y * 5.3 + p.x * 2.1);
}

/** What memory gives back for a place on the ground. */
float was(vec2 p)
{
    vec2 q = (p * 0.5 + 0.5) * vec2(AIR.xz) - 0.5;
    ivec2 c = ivec2(floor(q));
    vec2 f = q - vec2(c);
    float sum = 0.0;
    for (int n = 0; n < 4; ++n) {
        ivec2 corner = ivec2(n & 1, n >> 1);
        ivec2 k = clamp(c + corner, ivec2(0), ivec2(AIR.xz) - 1);
        vec2 w = mix(1.0 - f, f, vec2(corner));
        sum += remembered[k.y * int(AIR.x) + k.x] * w.x * w.y;
    }
    return sum;
}

uint ground_at(vec2 p)
{
    uvec2 c = uvec2(clamp((p * 0.5 + 0.5) * float(SIDE), vec2(0.0), vec2(SIDE - 1u)));
    return c.y * SIDE + c.x;
}

uint land_at(vec2 p)
{
    uvec2 c = uvec2(clamp((p * 0.5 + 0.5) * float(LANDS), vec2(0.0), vec2(LANDS - 1u)));
    return c.y * LANDS + c.x;
}

uint floor_at(vec2 p)
{
    uvec2 c = uvec2(clamp((p * 0.5 + 0.5) * vec2(AIR.xz), vec2(0.0), vec2(AIR.xz - 1u)));
    return c.y * AIR.x + c.x;
}

#ifdef HEAPS
// The hungry, two rows each: where, how large and how full, and then which way and how far it has rolled.
// One that falls apart has less than nothing in it.
layout(set = 0, binding = HEAPS, std430) readonly buffer Hungries { vec4 hungry[]; };
const uint MOST = 24u;

/** The one that is nearest for its size, and how near: 1 at its edge, and more further off. */
vec2 nearest(vec2 p)
{
    vec2 best = vec2(0.0, 1e9);
    for (uint n = 0u; n < MOST; ++n) {
        vec4 h = hungry[2u * n];
        float off = h.z > 0.0 ? distance(p, h.xy) / h.z : 1e9;
        if (off < best.y)
            best = vec2(float(n), off);
    }
    return best;
}
#endif
