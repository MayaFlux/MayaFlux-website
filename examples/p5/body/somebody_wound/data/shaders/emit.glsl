#version 460
layout(local_size_x = 256) in;

// The cells themselves. One that is afraid lets go, and is a grain in the air until it has calmed down.

layout(set = 0, binding = 0, std430) readonly buffer Cells { vec4 cells[]; };
layout(set = 0, binding = 1, std430) writeonly buffer Vertices { float vertices[]; };

layout(push_constant) uniform PC {
    uint width;
    uint height;
    float now;
    float down;  // pixels from top to bottom
    vec4 hand;   // on the skin, as the body knows it
    vec4 eye;    // where you are, and how much wider than high you see
    vec4 ahead;  // which way you look, and how wide
} pc;

const uint WIDTH = 1280u;

//CELL
//FIELDS
//THREAD

void main()
{
    uint i = gl_GlobalInvocationID.x;
    if (i >= pc.width * pc.height)
        return;

    vec4 cell = cells[i];
    float fear = cell.x;
    vec3 place = vec3(0.0, 0.0, 1000.0);
    vec3 colour = vec3(0.0);
    float size = 1.0;
    if (fear > 0.03 && i < SKIN * WIDTH) {
        vec3 way = direction(vec2(i % WIDTH, i / WIDTH) + 0.5, WIDTH);
        float s = clamp(asin(clamp(way.y, -1.0, 1.0)) / 1.1, -1.0, 1.0);
        float side = chance(i * 13u) < 0.5 ? asin(s) : 0.5 * TAU - asin(s);
        float whole = atan(way.z, way.x) - 0.35 * cos(side);
        vec3 astray = normalize(vec3(chance(i * 3u), chance(i * 3u + 1u), chance(i * 3u + 2u)) - 0.5);
        vec2 skin_ = vec2(cos(side), sin(side)) * THREAD;
        place = lies_at(whole, skin_, torn_at(whole), pc.now);
        place += astray * (0.03 + 0.55 * (1.0 - fear) * chance(i * 5u) * smoothstep(0.03, 0.3, fear));
        float away = distance(place, pc.eye.xyz);
        vec3 grain = mix(vec3(0.66, 0.84, 1.0), vec3(0.85, 0.16, 0.10), step(0.70, chance(i * 11u)));
        colour = grain * (0.35 + 0.65 * chance(i * 7u)) * exp(-0.14 * away) * smoothstep(0.03, 0.15, fear);
        size = clamp(3.4 / away, 1.6, 5.0);
    }

    uint b = i * 18u;
    float point[18] = float[](place.x, place.y, place.z, colour.r, colour.g, colour.b, 1.0, size, 0.0, 0.0,
        0.0, 1.0, 0.0, 1.0, 0.0, 0.0, 1.0, 0.0);
    for (uint k = 0u; k < 18u; ++k)
        vertices[b + k] = point[k];
}
