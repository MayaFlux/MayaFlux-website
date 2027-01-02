#version 460

// Water: dark where it is deep, brown where it carries soil, and everywhere a mirror.
// Where there is none, this is the earth under the grains.

layout(set = 1, binding = 0, std430) readonly buffer Told { vec4 told[]; };
layout(location = 0) in vec3 place;
layout(location = 1) in vec3 up;
layout(location = 2) in vec4 what;
layout(location = 0) out vec4 shown;

float corner(ivec2 c)
{
    uint n = uint(c.x + 4096) * 7919u + uint(c.y + 4096) * 104729u;
    n = (n ^ 61u) ^ (n >> 16u);
    n *= 9u;
    n ^= n >> 4u;
    n *= 0x27d4eb2du;
    n ^= n >> 15u;
    return float(n) / 4294967295.0;
}

float waves(vec2 p)
{
    ivec2 c = ivec2(floor(p));
    vec2 f = p - vec2(c);
    f = f * f * f * (f * (f * 6.0 - 15.0) + 10.0);
    return mix(mix(corner(c), corner(c + ivec2(1, 0)), f.x),
        mix(corner(c + ivec2(0, 1)), corner(c + ivec2(1, 1)), f.x), f.y) * 2.0 - 1.0;
}

/** Ripples go with the water. Two lots of them take turns, so that none is drawn out for long. */
float ripples(vec2 p, vec2 goes)
{
    float sum = 0.0;
    for (int n = 0; n < 2; ++n) {
        float t = fract(told[0].x * 0.6 + 0.5 * float(n));
        vec2 q = p - goes * (t - 0.5) * 0.35 + float(n) * 3.7;
        sum += (1.0 - abs(2.0 * t - 1.0)) * (waves(q * 46.0) + 0.45 * waves(q.yx * 103.0 + 2.0) + 0.16 * waves(q * 231.0));
    }
    return sum;
}

vec3 sky(vec3 r)
{
    vec3 high = mix(vec3(0.97, 0.97, 0.93), vec3(0.42, 0.55, 0.66), smoothstep(0.0, 0.75, r.y));
    return high + vec3(1.0, 0.90, 0.72) * 4.0 * pow(max(dot(r, normalize(vec3(-0.42, 0.34, -0.80))), 0.0), 260.0);
}

void main()
{
    float deep = what.x;
    if (deep < 0.0006) {
        shown = vec4(pow(vec3(0.40, 0.33, 0.28), vec3(2.2)), 1.0);
        return;
    }
    vec2 goes = what.zw * 1.2;
    float e = 0.0012;
    float here = ripples(place.xz, goes);
    vec2 ripple = vec2(ripples(place.xz + vec2(e, 0.0), goes) - here, ripples(place.xz + vec2(0.0, e), goes) - here) / e;
    vec3 normal = normalize(up - vec3(ripple.x, 0.0, ripple.y) * 0.0042 * smoothstep(0.0, 0.005, deep));
    vec3 looks = normalize(place - told[2].xyz);
    float mirror = 0.06 + 0.94 * pow(1.0 - max(dot(-looks, normal), 0.0), 5.0);
    float muddy = clamp(what.y / max(deep, 0.002) * 1.1 - 0.15, 0.0, 0.45);
    vec3 body = mix(vec3(0.010, 0.105, 0.150), vec3(0.34, 0.24, 0.17), muddy);
    float through = exp(-deep * mix(260.0, 360.0, muddy));
    vec3 r = reflect(looks, normal);
    r.y = abs(r.y);
    float edge = smoothstep(0.0006, 0.0016, deep);
    vec3 colour = body * (1.0 - through) * (1.0 - mirror) + sky(r) * mirror;
    float covers = 1.0 - through * (1.0 - mirror);
    shown = vec4(pow(max(colour, 0.0), vec3(2.2)), covers) * edge;
}
