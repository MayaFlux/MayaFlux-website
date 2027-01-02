// What every stage of the water knows: its cells, your stroke, and your hand.

layout(local_size_x = 8, local_size_y = 8, local_size_z = 4) in;

layout(set = 0, binding = 4, std430) readonly buffer Told { vec4 told[]; };

layout(push_constant) uniform PC {
    uint width;
    uint height;
    uint depth;
    uint pad;
    float cell_x;
    float cell_y;
    float cell_z;
} pc;

const uint LINE = 220u;
const uint STEPS = 512u;
const uint HEAD = LINE + STEPS;

bool held() { return told[HEAD].x > 0.5; }          // the stroke has not been let go yet
float since() { return told[HEAD].y; }              // seconds since it was
float passed() { return told[HEAD].z; }             // seconds from one picture to the next
float written() { return told[HEAD].w; }            // how much of the stroke is there
vec3 hand() { return told[HEAD + 1u].xyz; }
vec3 hand_goes() { return told[HEAD + 2u].xyz; }
vec3 lowest() { return told[HEAD + 3u].xyz; }       // the corner of the water

uvec3 cells() { return uvec3(pc.width, pc.height, pc.depth); }
vec3 cell_size() { return vec3(pc.cell_x, pc.cell_y, pc.cell_z); }
vec3 middle_of(uvec3 c) { return lowest() + (vec3(c) + 0.5) * cell_size(); }

uint at(ivec3 c)
{
    uvec3 k = uvec3(clamp(c, ivec3(0), ivec3(cells()) - 1));
    return (k.z * pc.height + k.y) * pc.width + k.x;
}

bool outside(uvec3 c) { return any(greaterThanEqual(c, cells())); }

float chance(uint n)
{
    n = (n ^ 61u) ^ (n >> 16u);
    n *= 9u;
    n ^= n >> 4u;
    n *= 0x27d4eb2du;
    n ^= n >> 15u;
    return float(n) / 4294967295.0;
}

/** The stroke: where it is, how wide, and how quick the hand was. */
vec4 line(float t)
{
    float n = clamp(t, 0.0, 1.0) * float(STEPS - 1u);
    uint k = min(uint(n), STEPS - 2u);
    return mix(told[LINE + k], told[LINE + k + 1u], n - float(k));
}

vec3 along(float t) { return normalize(vec3(line(t + 0.01).xy - line(t - 0.01).xy, 0.0) + 1e-6); }

/** How much ink is at a place while the stroke is held, and where on the stroke that is. */
vec2 ink_at(vec3 p)
{
    float best = 1e9;
    float where = 0.0;
    for (int n = 0; n < 96; ++n) {
        float t = (float(n) + 0.5) / 96.0;
        vec4 l = line(t);
        float off = length(p - vec3(l.xy, 0.0)) / max(l.z, 0.012);
        if (off < best && t <= written()) {
            best = off;
            where = t;
        }
    }
    return vec2(1.0 - smoothstep(0.55, 1.25, best), where);
}
