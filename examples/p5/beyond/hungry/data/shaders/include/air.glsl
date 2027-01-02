// What every stage of the air knows.

layout(local_size_x = 8, local_size_y = 8, local_size_z = 4) in;

layout(push_constant) uniform PC {
    uint width;
    uint height;
    uint depth;
    uint pad;
    float cell_x;
    float cell_y;
    float cell_z;
} pc;

#define TOLD 4
#define BETWEEN 5
#define REMEMBERED 7
#define HEAPS 8
#include "between.glsl"

// The ground as it is drawn: 18 numbers a cell, of which 8 is how alive it is and 9 how ripe.
layout(set = 0, binding = 6, std430) readonly buffer Ground { float ground[]; };

const vec3 LOWEST = vec3(-1.0, 0.0, -1.0);
vec3 cell_size() { return vec3(pc.cell_x, pc.cell_y, pc.cell_z); }
vec3 middle_of(uvec3 c) { return LOWEST + (vec3(c) + 0.5) * cell_size(); }
bool outside(uvec3 c) { return any(greaterThanEqual(c, AIR)); }

uint at(ivec3 c)
{
    uvec3 k = uvec3(clamp(c, ivec3(0), ivec3(AIR) - 1));
    return (k.z * AIR.y + k.y) * AIR.x + k.x;
}
