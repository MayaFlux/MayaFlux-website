#version 460

// The last light behind low cloud. It sinks as the marsh closes in.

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

// Torn cloud: the same noise at five sizes, each half as strong as the one before.
float cloud(vec2 p)
{
    float sum = 0.0, much = 0.5;
    for (int i = 0; i < 5; ++i) {
        sum += much * noise(p);
        p = mat2(1.6, 1.2, -1.2, 1.6) * p + 3.7;
        much *= 0.5;
    }
    return sum;
}

void main()
{
    vec3 look = normalize(in_place - inverse(transform.view)[3].xyz);
    float up = max(look.y, 0.0), t = told[1].y, temper = told[1].x;

    // One side of the horizon is still a little lighter than the other.
    float side = 0.5 + 0.5 * dot(normalize(look.xz), normalize(vec2(0.75, -0.65)));
    vec3 last_light = vec3(0.050, 0.064, 0.070) * pow(side, 3.0) + vec3(0.012, 0.020, 0.032);
    vec3 c = last_light * exp(-(4.5 + 7.0 * temper) * up) + vec3(0.004, 0.007, 0.013);

    // Cloud drifts over, flattened towards the horizon as cloud is.
    vec2 over = look.xz / (up + 0.10);
    float torn = cloud(0.55 * over + vec2(0.015 * t, 0.006 * t));
    float thick = smoothstep(0.38 - 0.10 * temper, 0.68, torn);
    c = mix(c, c * 0.35 + vec3(0.003, 0.005, 0.008), thick);
    float rim = smoothstep(0.34, 0.44, torn) * smoothstep(0.56, 0.44, torn);
    c += 0.55 * last_light * rim * exp(-3.0 * up);

    // A few stars where it is open.
    vec2 over_all = 260.0 * look.xz / (1.0 + up), cell = floor(over_all);
    vec2 middle = 0.3 + 0.4 * vec2(hash(cell + 3.0), hash(cell + 5.0));
    float star = step(0.994, hash(cell)) * smoothstep(0.26, 0.05, length(fract(over_all) - middle));
    star *= (1.0 - thick) * smoothstep(0.10, 0.35, up) * (1.0 - 0.7 * temper);
    c += vec3(0.30, 0.36, 0.45) * star * hash(cell + 7.0);

    // Down at the ground it is the same mist the ground fades into.
    c = mix(vec3(0.004, 0.007, 0.013), c, smoothstep(0.0, 0.06, up));
    c = c * (2.51 * c + 0.03) / (c * (2.43 * c + 0.59) + 0.14);
    out_color = vec4(c, 1.0);
}
