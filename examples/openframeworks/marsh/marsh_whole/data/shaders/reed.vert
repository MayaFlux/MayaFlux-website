#version 460

// One blade of reed. It stands on the mud, leans with the wind, and gives way to whoever is near.

layout(location = 0) in vec3 in_position;

layout(set = 0, binding = 0) uniform RenderTransformBlock {
    mat4 view;
    mat4 projection;
    mat4 geometry;
} transform;

// What the program tells every shader, once a frame.
//   0          you: where you stand, where you look, how fast you go
//   1          the marsh: its temper, the time, how closed in you are, how many live here
//   2  to 19   the air in the six horns, twelve places along each
//   20 to 25   the bulge and the dent of the pipe each horn is bad at
//   26 onward  every body, two at a time: where, how bright, how high; then how it moves,
//              how flawed it is, and which horn it is, with a half added while it plays
layout(std430, set = 1, binding = 0) readonly buffer Marsh { vec4 told[]; };

float hash(vec2 p)
{
    return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453);
}

float noise(vec2 p)
{
    vec2 i = floor(p), f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    return mix(mix(hash(i), hash(i + vec2(1, 0)), f.x),
        mix(hash(i + vec2(0, 1)), hash(i + vec2(1, 1)), f.x), f.y);
}

// How high the mud lies. Below about 0.45 it is under water.
float mud(vec2 p)
{
    return 0.55 * noise(p * 1.3) + 0.28 * noise(p * 3.7 + 4.0) + 0.12 * noise(p * 11.0)
        + 0.05 * noise(p * 37.0);
}

layout(location = 0) out vec3 out_place;
layout(location = 1) out vec3 out_light;

void main()
{
    float who = float(gl_InstanceIndex);
    float t = told[1].y, up = in_position.y;

    // Reeds grow in clumps: a few hundred places, and forty blades round each.
    float clump = floor(who / 40.0);
    vec2 middle = 34.0 * (vec2(hash(vec2(clump, 3.1)), hash(vec2(clump, 8.7))) - 0.5);
    float round = 6.2832 * hash(vec2(who, 1.7)), out_by = 0.55 * sqrt(hash(vec2(who, 5.3)));
    vec2 root = middle + out_by * vec2(cos(round), sin(round));
    float tall = mix(0.35, 1.25, hash(vec2(clump, 2.2))) * mix(0.55, 1.0, hash(vec2(who, 9.1)));
    tall *= smoothstep(0.40, 0.47, mud(root));

    // They lean outwards, and the wind crosses all of them.
    vec2 own = vec2(hash(vec2(who, 4.4)), hash(vec2(who, 6.6))) - 0.5;
    vec2 lean = 0.35 * (root - middle) + 0.10 * own;
    float gust = noise(0.35 * root + vec2(0.5 * t, 0.2 * t));
    lean += vec2(0.30, 0.12) * gust + 0.03 * sin(2.3 * t + 0.7 * who);

    // They part for you, and close again behind you.
    vec2 from = root - vec2(told[0].x, -told[0].y);
    float near = length(from) + 0.001;
    lean += 0.9 * from / near * exp(-1.3 * near * near);
    tall *= smoothstep(0.35, 1.1, near);

    float thin = 0.0075 * (1.0 - 0.85 * up);
    vec3 place = vec3(root.x, 0.0, root.y);
    place.xz += lean * tall * up * up + thin * in_position.xz;
    place.y = tall * up * (1.0 - 0.25 * dot(lean, lean) * up);

    // They are dark. A singer close by catches them, more from the side it is on.
    vec3 light = vec3(0.0), skin = normalize(vec3(in_position.x + 0.001, 0.0, in_position.z));
    int last = 26 + 2 * int(told[1].w);
    for (int i = 26; i < last; i += 2) {
        if (told[i].z < 0.02) {
            continue;
        }
        vec3 to = vec3(told[i].x, 0.12, -told[i].y) - place;
        float d2 = dot(to, to);
        float high = smoothstep(0.1, 0.9, told[i].w);
        vec3 hue = mix(vec3(1.0, 0.42, 0.10), vec3(0.25, 0.95, 0.75), high);
        float faces = 0.45 + 0.55 * max(dot(skin, normalize(to)), 0.0);
        light += hue * told[i].z * faces * 0.05 / (0.05 + d2);
    }
    out_place = place;
    out_light = light + vec3(0.004, 0.007, 0.011) * (0.3 + up);
    gl_Position = transform.projection * transform.view * vec4(place, 1.0);
}
