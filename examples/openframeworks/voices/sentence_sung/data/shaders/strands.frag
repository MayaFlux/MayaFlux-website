#version 460

// What five singers really sang. Up is height, from a low hum to the top of a voice. Three of them
// stand on the right and two on the left, and what they have sung moves away across the others. A
// vowel is a strand with all of its overtones above it. A consonant has no height, so it is spray.
// Where the overtones of two singers meet, they are in tune, and it turns to light.

layout(location = 2) in vec3 in_placed_pos;
layout(location = 0) out vec4 out_color;

const int singers = 5;
const int kept = 1024;

// for every moment and singer: x how loud, y how high, z how sure that is, w how much it hisses
layout(std430, set = 1, binding = 0) readonly buffer Moments { vec4 moments[]; };
// x the newest moment, y whether the hand holds them, z whether it listens to you, w seconds
layout(std430, set = 1, binding = 1) readonly buffer Now { vec4 now; vec4 stands[singers]; };

const vec3 hues[singers] = vec3[](
    vec3(1.00, 0.22, 0.10), vec3(1.00, 0.55, 0.08), vec3(0.98, 0.30, 0.55),
    vec3(0.10, 0.62, 0.72), vec3(0.28, 0.30, 1.00));

vec4 moment(int who, float age)
{
    age = clamp(age, 0.0, float(kept - 3));
    int whole = int(age);
    int newest = int(now.x) + 2 * kept;
    return mix(moments[((newest - whole) % kept) * singers + who],
        moments[((newest - whole - 1) % kept) * singers + who], fract(age));
}

float hash(vec2 p)
{
    return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453);
}

void main()
{
    vec2 at = in_placed_pos.xy / 0.8284;
    float up = (at.y + 0.93) * 2.55; // octaves above the lowest
    float tone = 72.0 * exp2(up);

    float height = 0.0, met = 0.0;
    vec3 colour = vec3(0.0), spray = vec3(0.0);
    for (int who = 0; who < singers; ++who) {
        float way = who % 2 == 0 ? -1.0 : 1.0;
        float away = (at.x - (-way * 1.12 + 0.36 * stands[who].x)) * way;
        if (away < -0.06) {
            continue;
        }

        // Lately is wide and long ago is narrow, as it is when one remembers.
        float age = max(away, 0.0) * 92.0 * (1.0 + 0.45 * max(away, 0.0));
        vec4 own = moment(who, age);
        float gone = away < 0.0 ? exp(away * 60.0) : exp(-0.20 * away * away);
        float near = 1.0 - 0.45 * stands[who].y;
        float loud = smoothstep(0.02, 0.75, own.x) * gone * near;
        if (loud < 0.004) {
            continue;
        }

        float n = max(round(tone / own.y), 1.0);
        float off = abs(up - log2(n * max(own.y, 40.0) / 72.0));
        float part = loud * own.z * pow(n, -0.55) * smoothstep(15.0, 9.0, n);
        float wide = (0.012 + 0.052 * loud) / (0.75 + 0.25 * n);
        float strand = part * exp(-off * off / (wide * wide));
        float glow = part * 0.10 * exp(-off / (3.5 * wide));

        met += min(strand, 1.0 - met) * step(0.12, height);
        height += strand;
        colour += hues[who] * (strand + glow);
        float mouth = exp(-abs(away) * 30.0);
        colour += mix(hues[who], vec3(1.0, 0.9, 0.75), 0.5) * strand * 1.6 * mouth;

        // A hiss is high and a thud is low.
        vec2 grid = vec2((now.x - age) * 1.7, up * 74.0);
        vec2 cell = floor(grid);
        vec2 inside = fract(grid) - 0.5;
        float lies = mix(1.6, 4.3, smoothstep(0.02, 0.5, own.w));
        float dust = step(1.0 - 0.17 * own.x * (1.0 - own.z), hash(cell + float(who) * 17.0))
            * smoothstep(0.5, 0.1, length(inside));
        spray += mix(hues[who], vec3(1.0, 0.93, 0.82), 0.55) * dust
            * exp(-1.3 * (up - lies) * (up - lies)) * (0.35 + loud);
    }

    vec2 rises = vec2(dFdx(height), -dFdy(height)) / max(fwidth(in_placed_pos.x), 1e-6);
    vec2 slope = clamp(0.011 * rises, -3.0, 3.0);
    vec3 normal = normalize(vec3(-slope, 1.0));
    vec3 lamp = normalize(vec3(0.35, 0.75, 0.55));
    float light = max(dot(normal, lamp), 0.0);
    float shine = pow(max(dot(reflect(-lamp, normal), vec3(0.0, 0.0, 1.0)), 0.0), 18.0);

    vec3 c = mix(vec3(0.020, 0.010, 0.022), vec3(0.006, 0.010, 0.020), smoothstep(-1.0, 1.0, at.y));
    c += colour * (0.30 + 1.15 * light) + shine * height * vec3(1.0, 0.9, 0.78) * 0.35;
    c += vec3(1.0, 0.92, 0.78) * met * 0.9;
    c += spray * 0.8;

    // While it listens to you there is a red breath over all of it.
    c += now.z * (0.05 + 0.04 * sin(now.w * 5.0)) * vec3(1.0, 0.2, 0.15) * (1.2 - abs(at.y));

    c = c * (2.51 * c + 0.03) / (c * (2.43 * c + 0.59) + 0.14);
    out_color = vec4(c, 1.0);
}
