// What every shader of the marsh shares: what the program tells it, and what the night does.

layout(set = 0, binding = 0) uniform RenderTransformBlock {
    mat4 view;
    mat4 projection;
    mat4 geometry;
} transform;

// Once a frame: you, and the marsh.
layout(std430, set = 1, binding = 0) readonly buffer Place {
    vec2 at; // where you stand
    vec2 ahead; // where you look
    float temper;
    float seconds;
    float closed; // how much of the round about you is taken
    float bodies; // how many live here
} place;

struct Body {
    vec2 at;
    float glow; // how loud it is heard, which is how bright it is
    float high; // from the lowest voice to the highest
    vec2 speed;
    float flaw; // how far it is from perfect
    float horn; // which one it plays, with a half added while it does
};
layout(std430, set = 1, binding = 1) readonly buffer Bodies { Body bodies[]; };

vec3 eye()
{
    return inverse(transform.view)[3].xyz;
}

vec3 colour_of(float high)
{
    return mix(vec3(1.0, 0.42, 0.10), vec3(0.25, 0.95, 0.75), smoothstep(0.1, 0.9, high));
}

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

// Whatever is far away fades into the mist, and the mist thickens with the temper.
vec4 seen(vec3 c, float away)
{
    c = mix(vec3(0.004, 0.007, 0.013), c, exp(-(0.085 + 0.075 * place.temper) * away));
    return vec4(c * (2.51 * c + 0.03) / (c * (2.43 * c + 0.59) + 0.14), 1.0);
}
