#version 460
#extension GL_GOOGLE_include_directive : enable

// One corner of the water. It stands as high as the bed says.

layout(set = 0, binding = 0) uniform View { mat4 view; mat4 projection; mat4 geometry; };
#define BED_SET 1
#define BED 1
#include "include/bed.glsl"
layout(location = 0) out vec3 place;
layout(location = 1) out vec3 up;
layout(location = 2) out vec4 what; // how deep, how much soil, and which way

float stands(ivec2 c)
{
    float deep = bed_of(c, 1);
    return bed_of(c, 0) + (deep > 0.0005 ? deep : -0.0030);
}

float calm(ivec2 c)
{
    return 0.5 * stands(c) + 0.125 * (stands(c + ivec2(1, 0)) + stands(c - ivec2(1, 0)) + stands(c + ivec2(0, 1))
        + stands(c - ivec2(0, 1)));
}

void main()
{
    const ivec2 corners[6] = ivec2[6](ivec2(0, 0), ivec2(1, 0), ivec2(0, 1), ivec2(0, 1), ivec2(1, 0), ivec2(1, 1));
    int n = gl_VertexIndex / 6;
    ivec2 c = ivec2(n % (WIDE - 1), n / (WIDE - 1)) + corners[gl_VertexIndex % 6];
    vec2 p = (vec2(c) + 0.5) * CELL - 1.0;
    place = vec3(p.x, calm(c), p.y);
    up = normalize(vec3(calm(c - ivec2(2, 0)) - calm(c + ivec2(2, 0)), 4.0 * CELL,
        calm(c - ivec2(0, 2)) - calm(c + ivec2(0, 2))));
    vec2 falls = -vec2(stands(c + ivec2(2, 0)) - stands(c - ivec2(2, 0)), stands(c + ivec2(0, 2)) - stands(c - ivec2(0, 2)));
    what = vec4(bed_of(c, 1), bed_of(c, 2), falls / (4.0 * CELL));
    gl_Position = projection * view * vec4(place, 1.0);
}
