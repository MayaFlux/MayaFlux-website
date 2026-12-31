#version 460

// Strings over dark wood. told[0] is the time, how near sam is, how much light is left, and how
// hard a skin was struck. told[1] is where the reed is, if it sounds, and how far the smoke is to
// its next place. Then fourteen strings: how high, how much each shakes, and what it is. Then the
// smoke, from the newest: how high the reed was, and if it sounded.
layout(location = 2) in vec3 placed;
layout(location = 0) out vec4 shown;
layout(std430, set = 1, binding = 0) readonly buffer Told { vec4 told[]; };

const float bridge = 1.36;
const float nut = -1.95;

float grain(vec2 p)
{
    vec2 i = floor(p), f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    vec4 h = fract(sin(vec4(dot(i, vec2(127.1, 311.7)), dot(i + vec2(1, 0), vec2(127.1, 311.7)),
        dot(i + vec2(0, 1), vec2(127.1, 311.7)), dot(i + 1.0, vec2(127.1, 311.7)))) * 43758.5453);
    return mix(mix(h.x, h.y, f.x), mix(h.z, h.w, f.x), f.y);
}

float rough(vec2 p)
{
    return 0.5 * grain(p) + 0.28 * grain(2.3 * p + 4.0) + 0.15 * grain(5.1 * p + 9.0)
        + 0.07 * grain(11.3 * p + 2.0);
}

// Where the lamp is reflected in something round that lies along x.
float glint(vec2 at, vec3 lamp, float tight)
{
    vec3 to = lamp - vec3(at, 0.0);
    float along = normalize(to + vec3(0.0, 0.0, length(to))).x;
    return exp(-tight * along * along);
}

void main()
{
    vec2 at = placed.xy / 0.8284;
    float reach = clamp((at.x - nut) / (bridge - nut), 0.0, 1.0);
    float fan = mix(1.13, 0.80, reach); // the strings come together towards the bridge
    float high = at.y / fan;
    float time = told[0].x, near = told[0].y, light = told[0].z, hit = told[0].w;
    vec3 lamp = vec3(mix(-1.05, bridge - 0.12, near), 0.30, 0.72);
    vec3 warm = vec3(1.0, 0.70, 0.38);
    vec3 to = lamp - vec3(at, 0.0);
    float fall = (0.20 + 0.14 * hit + 0.80 * light) / (0.50 + 0.62 * dot(to, to));

    // The neck: long grain, worn lighter where hands have been.
    float fibre = rough(vec2(at.x * 1.6, at.y * 26.0));
    float broad = rough(vec2(at.x * 0.7 + 3.0, at.y * 3.2));
    vec3 c = mix(vec3(0.030, 0.012, 0.007), vec3(0.120, 0.052, 0.024), 0.55 * fibre + 0.45 * broad);
    c *= 0.8 + 0.5 * smoothstep(0.75, 0.1, abs(at.y - 0.05));

    // Frets of brass, bowed, with a shadow away from the lamp. They are nearer together higher up.
    for (int i = 0; i < 5; ++i) {
        float k = float(i), x = -1.42 + 0.62 * k - 0.045 * k * k + 0.075 * at.y * at.y;
        float d = at.x - x;
        float side = clamp(5.0 * (lamp.x - x), -1.0, 1.0);
        c *= 1.0 - 0.6 * exp(-pow((d + 0.045 * side) / 0.034, 2.0));
        float body = smoothstep(0.0200, 0.0150, abs(d));
        float turn = d / 0.0200;
        vec3 l = normalize(lamp - vec3(at, 0.0));
        float face = max(dot(normalize(vec3(turn, 0.0, sqrt(max(1.0 - turn * turn, 0.0)) + 0.1)),
            normalize(l + vec3(0, 0, 1))), 0.0);
        float worn = 0.6 + 0.8 * rough(vec2(at.x * 30.0, at.y * 7.0 + k));
        vec3 brass = vec3(0.085, 0.045, 0.014) + vec3(0.50, 0.29, 0.10) * pow(face, 22.0);
        c = mix(c, worn * brass, body);
    }

    // The bridge: bone, and curved, so that a string goes on touching it.
    float over = (at.x - bridge) / 0.13;
    float on = smoothstep(1.0, 0.93, abs(over)) * smoothstep(1.02, 0.99, abs(at.y));
    c *= 1.0 - 0.6 * exp(-pow((at.x - bridge + 0.17) / 0.06, 2.0));
    vec3 bone = mix(vec3(0.42, 0.34, 0.23), vec3(0.60, 0.51, 0.37), rough(at * vec2(9.0, 3.0)));
    bone *= 0.35 + 0.65 * sqrt(max(1.0 - over * over, 0.0));
    bone += vec3(0.30, 0.25, 0.18) * exp(-pow((over + 0.35) / 0.16, 2.0));
    bone *= 1.0 - 0.35 * smoothstep(0.55, 0.95, abs(at.y));
    c = mix(c, bone, on);
    c *= warm * fall * 2.5;

    // The strings.
    float belly = sin(3.14159 * reach);
    for (int i = 0; i < 14; ++i) {
        vec4 one = told[2 + i];
        float thick = one.z > 1.5 ? 0.0090 : one.z > 0.5 ? 0.0062 : 0.0046;
        float swing = min(0.55 * one.y, 0.060) * belly;
        float d = at.y - one.x * fan;

        float below = d + 0.024 + 0.014 * reach; // its shadow on the wood
        c *= 1.0 - 0.5 * exp(-pow(below / (thick * 2.0 + swing), 2.0)) * (1.0 - 0.6 * on);

        // Shaking too fast to see, it is a veil, and brightest where it turns round.
        float wide = swing + thick;
        float inside = clamp(1.0 - pow(d / wide, 2.0), 0.0, 1.0);
        float still = smoothstep(thick, 0.3 * thick, abs(d));
        float hum = 0.75 + 0.25 * sin(61.0 * time + 9.0 * at.x + 2.1 * one.w);
        float veil = smoothstep(0.0, 0.25, inside) * (0.10 + 0.30 / sqrt(inside + 0.05)) * hum;
        float there = mix(still, veil * mix(1.0, 0.30, min(swing / 0.03, 1.0)),
            smoothstep(0.0005, 0.005, swing));
        float rung = min(11.0 * one.y, 1.0);
        vec3 metal = one.z > 1.5 ? vec3(0.80, 0.42, 0.16) : vec3(0.82, 0.74, 0.62);
        float shine = 0.20 + 1.6 * glint(vec2(at.x, at.y), lamp, 20.0);
        c += there * metal * warm * fall * shine * 1.9;
        c += there * rung * vec3(1.0, 0.60, 0.24) * 1.15;
        c += exp(-pow(d / (0.5 * thick), 2.0)) * rung * vec3(1.0, 0.70, 0.36) * 0.35;
        c += rung * vec3(0.30, 0.12, 0.035) * exp(-abs(d) / 0.060) * 0.34 * (0.35 + belly);
    }

    // The reed: smoke that drifts over the strings, and has been where the reed has been.
    const float drift = 0.0205, start = -1.70;
    const int last = 142;
    vec2 air = vec2(at.x * 1.7 - 0.45 * time, at.y * 2.0 + 0.10 * time);
    float far = clamp((at.x - start) / (drift * float(last)), 0.0, 1.0);
    vec2 blown = at + (vec2(rough(air), rough(air + 31.0)) - 0.5) * vec2(0.10, 0.34) * far;
    int middle = int((blown.x - start) / drift - told[1].z);
    float smoke = 0.0;
    for (int i = max(middle - 7, 0); i <= min(middle + 7, last - 1); ++i) {
        vec4 a = told[16 + i], b = told[17 + i];
        vec2 from = vec2(start + drift * (float(i) + told[1].z), a.x * fan);
        vec2 way = vec2(drift, (b.x - a.x) * fan);
        float t = clamp(dot(blown - from, way) / dot(way, way), 0.0, 1.0);
        float age = (float(i) + t) / float(last);
        float wide = 0.013 + 0.085 * age;
        float d = length(blown - from - t * way) / wide;
        float thin = 1.0 / (1.0 + 14.0 * length(way)); // it was there for a shorter time
        smoke = max(smoke, mix(a.y, b.y, t) * exp(-d * d) * thin * pow(1.0 - age, 1.1));
    }
    float wisps = rough(vec2(at.x * 4.0 - 1.0 * time, high * 15.0 + 0.4 * time));
    smoke *= mix(1.25, 0.35 + 1.7 * wisps, smoothstep(0.0, 0.25, far));
    vec3 lit = vec3(1.0, 0.80, 0.58) * (0.26 + 0.95 * fall);
    c = mix(c, lit, clamp(0.72 * smoke, 0.0, 0.9));
    float ember = length((at - vec2(start, told[1].x * 1.11)) * vec2(1.0, 1.3));
    float burns = 0.55 * exp(-ember * ember / 0.0011) + 0.16 * exp(-ember / 0.09);
    c += told[1].y * vec3(1.0, 0.42, 0.13) * burns;

    c *= 1.0 - 0.20 * dot(at * vec2(0.45, 0.8), at * vec2(0.45, 0.8));
    c = c * (2.51 * c + 0.03) / (c * (2.43 * c + 0.59) + 0.14);
    shown = vec4(c, 1.0);
}
