#version 460

// Wet ground at night. It has no light of its own: it shows who is singing.

layout(location = 0) in vec3 in_place;
layout(location = 0) out vec4 out_color;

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

vec3 colour_of(float high)
{
    return mix(vec3(1.0, 0.42, 0.10), vec3(0.25, 0.95, 0.75), smoothstep(0.1, 0.9, high));
}

void main()
{
    vec3 eye = inverse(transform.view)[3].xyz;
    vec3 look = in_place - eye;
    float away = length(look);
    look /= away;
    vec2 p = in_place.xz;
    float temper = told[1].x;
    int last = 26 + 2 * int(told[1].w);

    // The slope of the mud, felt over a wider step further away.
    float h = mud(p), fine = 0.02 + 0.004 * away;
    vec2 slope = vec2(mud(p + vec2(fine, 0.0)) - h, mud(p + vec2(0.0, fine)) - h) / fine;

    // Low places hold water, which is flat and mirrors.
    float water = smoothstep(0.50, 0.40, h);
    slope *= (0.55 + 0.75 * temper) * (1.0 - water);
    vec3 n = normalize(vec3(-slope.x, 1.0, -slope.y));

    // Whatever moves in the dark still moves the water, and so does whoever sings in it.
    vec2 stirred = vec2(0.0);
    if (water > 0.01 && away < 12.0) {
        for (int i = 26; i < last; i += 2) {
            vec2 from = p - vec2(told[i].x, -told[i].y);
            float d = length(from) + 0.001;
            if (d > 1.6) {
                continue;
            }
            float speed = length(told[i + 1].xy);
            float ring = min(speed, 0.9) * sin(34.0 * d - 40.0 * speed) * exp(-2.6 * d);
            ring += 0.30 * told[i].z * sin(60.0 * d - 9.0 * told[1].y) * exp(-3.4 * d);
            stirred += from / d * ring;
        }
        n = normalize(n + 0.34 * water * vec3(stirred.x, 0.0, stirred.y));
    }
    vec3 back = reflect(look, n);
    float shine = 0.05 + 0.95 * pow(1.0 - max(dot(n, -look), 0.0), 4.0);
    shine *= mix(0.05, 0.9, water);

    vec3 c = vec3(0.0);
    for (int i = 26; i < last; i += 2) {
        vec4 body = told[i];
        if (body.z < 0.004) {
            continue;
        }
        vec3 to = vec3(body.x, 0.12, -body.y) - in_place;
        float d2 = dot(to, to);

        // On the mud its light falls off quickly. In the water it is seen as in a mirror.
        float lands = 0.075 * max(dot(n, normalize(to)), 0.0) / (0.03 + d2);
        float beside = length(cross(back, to));
        float mirrored = dot(back, to) > 0.0 ? exp(-beside * beside / (0.012 + 0.0016 * d2)) : 0.0;
        c += colour_of(body.w) * body.z
            * (lands * mix(0.55, 0.10, water) + 1.3 * shine * mirrored);
    }

    // A little of the night, and more of it where the water is disturbed.
    c += vec3(0.006, 0.010, 0.018) * (0.4 + 0.6 * h);
    c += vec3(0.02, 0.035, 0.06) * shine * (1.0 + 2.2 * length(stirred));
    c *= mix(1.0, 0.72 + 0.28 * water, temper);

    c = mix(vec3(0.004, 0.007, 0.013), c, exp(-(0.085 + 0.075 * temper) * away));
    c = c * (2.51 * c + 0.03) / (c * (2.43 * c + 0.59) + 0.14);
    out_color = vec4(c, 1.0);
}
