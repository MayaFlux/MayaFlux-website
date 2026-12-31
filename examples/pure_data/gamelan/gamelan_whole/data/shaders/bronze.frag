#version 460

// Bronze on a dark floor, seen from above. told[0] is how far it is to the gong, the time, and how
// many keys there are. Two for each key follow: where and how large, and what it is, how strongly
// it rings, whether the hand is over it, and which of its row it is.
layout(location = 2) in vec3 placed;
layout(location = 0) out vec4 shown;
layout(std430, set = 1, binding = 0) readonly buffer Told { vec4 told[]; };

float grain(vec2 p)
{
    vec2 i = floor(p), f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    vec4 h = fract(sin(vec4(dot(i, vec2(127.1, 311.7)), dot(i + vec2(1, 0), vec2(127.1, 311.7)),
        dot(i + vec2(0, 1), vec2(127.1, 311.7)), dot(i + 1.0, vec2(127.1, 311.7)))) * 43758.5453);
    return mix(mix(h.x, h.y, f.x), mix(h.z, h.w, f.x), f.y);
}
float rough(vec2 p) { return 0.55 * grain(p) + 0.28 * grain(2.3 * p + 4.0) + 0.17 * grain(5.1 * p + 9.0); }

float box(vec2 p, vec2 b, float r)
{
    vec2 q = abs(p) - b + r;
    return length(max(q, 0.0)) + min(max(q.x, q.y), 0.0) - r;
}

// How high a key stands at a place, and how far inside its edge that is.
float stands(int k, vec2 at, out float inside)
{
    vec4 where = told[1 + 2 * k], is = told[2 + 2 * k];
    vec2 p = at - where.xy;
    if (is.x < 0.5) {
        float d = box(p, where.zw, 0.022);
        inside = -d;
        return 0.050 * (1.0 - pow(clamp(1.0 + d / 0.030, 0.0, 1.0), 2.4)) + 0.012 * (1.0 - pow(abs(p.x) / where.z, 2.0));
    }
    float r = length(p) / where.z;
    inside = (1.0 - r) * where.z;
    float boss = is.x < 1.5 ? 0.30 : 0.23;
    float dome = 0.55 * where.z * sqrt(max(1.0 - pow(r, 5.0), 0.0));
    float rim = -0.10 * where.z * smoothstep(0.52, 0.60, r) * smoothstep(0.96, 0.80, r);
    return dome + rim + 0.34 * where.z * sqrt(max(1.0 - pow(r / boss, 2.0), 0.0));
}

// What ringing does to the skin: the pattern sand would lie in.
float shivers(int k, vec2 at, float time)
{
    vec4 where = told[1 + 2 * k], is = told[2 + 2 * k];
    vec2 p = (at - where.xy) / where.zw;
    if (is.x < 0.5) {
        return cos(3.6 * p.y) * sin(31.0 * time + is.w) + 0.5 * cos(8.2 * p.y) * cos(2.0 * p.x) * sin(53.0 * time);
    }
    float r = length(p), turn = atan(p.y, p.x);
    return cos(9.0 * r) * sin(27.0 * time) + 0.7 * r * cos(4.0 * turn) * cos(14.0 * r) * sin(41.0 * time + is.w);
}

void main()
{
    vec2 at = placed.xy / 0.8284;
    float way = told[0].x, time = told[0].y;
    int keys = int(told[0].z);

    // The lamp goes round with the line, and stands over the gong when it is due.
    float turn = 6.28318 * way;
    vec3 lamp = vec3(-1.55 * sin(turn), 0.42 - 0.95 * (1.0 - cos(turn)) * 0.5, 0.62);

    float planks = at.y * 5.2;
    float wood = rough(vec2(at.x * 2.2 + 7.0 * floor(planks), planks * 9.0));
    vec3 c = mix(vec3(0.021, 0.012, 0.008), vec3(0.060, 0.032, 0.018), wood);
    c *= 0.65 + 0.35 * smoothstep(0.0, 0.05, abs(fract(planks) - 0.5) * 2.0 - 0.0) * smoothstep(1.0, 0.965, abs(fract(planks) - 0.5) * 2.0);
    vec3 to = lamp - vec3(at, 0.0);
    float near = 1.0 / (0.35 + 1.25 * dot(to, to));
    vec3 warm = vec3(1.0, 0.74, 0.44);
    float shade = 1.0;
    vec3 thrown = vec3(0.0);
    int on = -1;
    for (int k = 0; k < keys; ++k) {
        vec4 where = told[1 + 2 * k], is = told[2 + 2 * k];
        vec2 p = at - where.xy + normalize(to.xy + 1e-4) * 0.055 * (is.x < 0.5 ? 0.6 : 0.4 + 3.0 * where.z);
        float d = is.x < 0.5 ? box(p, where.zw, 0.022) : length(p) - where.z;
        shade *= mix(0.30, 1.0, smoothstep(-0.02, 0.055, d));
        float out_ = is.x < 0.5 ? box(at - where.xy, where.zw, 0.022) : length(at - where.xy) - where.z;
        if (out_ < 0.0) on = k;
        thrown += is.y * is.y * vec3(0.30, 0.15, 0.045) * exp(-9.0 * max(out_, 0.0)) * 0.45;
    }
    c *= warm * near * 2.3 * shade;
    c += thrown * (0.35 + 0.9 * wood);

    if (on >= 0) {
        vec4 where = told[1 + 2 * on], is = told[2 + 2 * on];
        float inside, other, e = 0.0022;
        float h = stands(on, at, inside);
        vec2 slope = vec2(stands(on, at + vec2(e, 0), other) - h, stands(on, at + vec2(0, e), other) - h) / e;
        float shake = is.y * 0.17;
        slope += shake * vec2(shivers(on, at + vec2(0.01, 0), time) - shivers(on, at - vec2(0.01, 0), time),
            shivers(on, at + vec2(0, 0.01), time) - shivers(on, at - vec2(0, 0.01), time));
        // Hammered, and polished where it is struck.
        float worn = is.x < 0.5 ? exp(-9.0 * dot((at - where.xy) / where.w, (at - where.xy) / where.w) * vec2(1).x) : exp(-14.0 * dot(at - where.xy, at - where.xy) / (where.z * where.z));
        slope += (1.0 - 0.7 * worn) * 0.16 * (vec2(rough(at * 34.0), rough(at * 34.0 + 21.0)) - 0.5);
        vec3 n = normalize(vec3(-slope, 1.0));
        vec3 l = vec3(at, h);
        l = lamp - l;
        float far = dot(l, l);
        l = normalize(l);
        vec3 half_ = normalize(l + vec3(0, 0, 1));
        vec3 metal = mix(vec3(0.30, 0.135, 0.040), vec3(0.66, 0.38, 0.135), 0.35 + 0.65 * worn);
        metal = mix(metal, vec3(0.085, 0.090, 0.060), 0.55 * smoothstep(0.52, 0.80, rough(at * 7.0 + float(on))) * (1.0 - worn));
        float light = max(dot(n, l), 0.0) / (0.30 + 1.05 * far);
        float shine = pow(max(dot(n, half_), 0.0), 46.0) / (0.25 + 0.8 * far);
        vec3 b = metal * warm * (0.10 + 1.55 * light) + (metal * 1.6 + 0.12) * warm * shine * 1.5;
        b += metal * 0.16 * pow(1.0 - n.z, 1.5);
        b += is.y * (metal * 0.75 + vec3(0.10, 0.045, 0.008)) * (0.55 + 0.45 * worn);
        b += is.z * metal * 0.35;
        c = mix(c, b, smoothstep(0.0, 0.004, inside));
    }
    c *= 1.0 - 0.16 * dot(at * vec2(0.5, 0.85), at * vec2(0.5, 0.85));
    c = c * (2.51 * c + 0.03) / (c * (2.43 * c + 0.59) + 0.14);
    shown = vec4(c, 1.0);
}
