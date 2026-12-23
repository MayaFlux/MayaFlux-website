#ifndef STIRRED_GLSL
#define STIRRED_GLSL

#include "include/volume_common.glsl"

layout(local_size_x = 8, local_size_y = 8, local_size_z = 4) in;

struct Stirrer {
    vec4 at_radius;
    vec4 velocity_rate;
};

layout(set = 0, binding = 4, std430) readonly buffer Stirrers {
    Stirrer stirrers[];
};

layout(push_constant) uniform PC {
    uint width;
    uint height;
    uint depth;
    uint pad0;
    float cell_size_x;
    float cell_size_y;
    float cell_size_z;
    float elapsed;
    float center_x;
    float center_y;
    float center_z;
    float radius;
    float rate;
    float time_step;
    float falloff;
    float pad1;
    float bounds_min_x;
    float bounds_min_y;
    float bounds_min_z;
    float pad2;
} pc;

uvec3 dims()
{
    return uvec3(pc.width, pc.height, pc.depth);
}

vec3 cell_centre(uvec3 cell)
{
    vec3 size = vec3(pc.cell_size_x, pc.cell_size_y, pc.cell_size_z);
    return vec3(pc.bounds_min_x, pc.bounds_min_y, pc.bounds_min_z) + (vec3(cell) + 0.5) * size;
}

float reach(int which, vec3 at)
{
    vec3 away = at - stirrers[which].at_radius.xyz;
    float radius = stirrers[which].at_radius.w;
    return exp(-dot(away, away) / (radius * radius));
}

#endif
