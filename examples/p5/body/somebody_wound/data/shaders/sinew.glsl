#version 460

// Every sinew is a surface that asks the cells where it is: seven of them, all the way round.

layout(set = 0, binding = 0) uniform View {
    mat4 view;
    mat4 projection;
    mat4 geometry;
};
layout(set = 0, binding = 1, std430) readonly buffer Cells { vec4 cells[]; };
layout(set = 1, binding = 0, std430) readonly buffer Told { vec4 told; }; // your hand, and now

layout(location = 0) out vec3 place;
layout(location = 1) out vec3 facing;
layout(location = 2) out vec3 way;
layout(location = 3) out vec3 is; // how well it knows you, how raw, how torn

const uint WIDTH = 1280u;
const int LENGTHS = 3000;
const int ROUND = 20;

//CELL
//FIELDS
//THREAD

void main()
{
    int quad = gl_VertexIndex / 6;
    int corner = gl_VertexIndex % 6;
    vec2 uv = vec2[](vec2(0, 0), vec2(1, 0), vec2(1, 1), vec2(0, 0), vec2(1, 1), vec2(0, 1))[corner];
    int around = quad % ROUND;
    int sinew = (quad / ROUND) % SINEWS;
    int length_ = quad / (ROUND * SINEWS);
    float whole = (float(length_) + uv.x) / float(LENGTHS) * TAU;
    float round_ = (float(around) + uv.y) / float(ROUND);

    vec4 cell, c;
    vec3 w;
    float raw, torn, r, t;
    place = sinew_at(whole, sinew, round_, told, told.w, way, cell, raw, torn);
    vec3 ahead = sinew_at(whole + 0.0009, sinew, round_, told, told.w, w, c, r, t) - place;
    vec3 beside = sinew_at(whole, sinew, round_ + 0.012, told, told.w, w, c, r, t) - place;
    facing = cross(ahead, beside);
    is = vec3(smoothstep(0.25, 0.95, cell.z), raw, torn);
    gl_Position = projection * view * vec4(place, 1.0);
}
