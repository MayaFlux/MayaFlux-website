#version 460

// The last seconds against themselves, as long as they felt. The middle is now, and away from it is
// longer ago, both across and up. Nothing here is a wave that was drawn: every bend is how long
// some moment was to one of the voices.

layout(location = 2) in vec3 in_placed_pos;
layout(location = 0) out vec4 out_color;

const int voices = 5;
const int kept = 1024;

// for every moment and voice: x level, y hiss, z how long it felt (-1 to 1), w how long to all
layout(std430, set = 1, binding = 0) readonly buffer Moments { vec4 moments[]; };

// first: newest place, how much they are one, moments so far. Then for every voice: how far
// behind it is, how sure that is.
layout(std430, set = 1, binding = 1) readonly buffer Judged { vec4 judged[]; };

const float reach = 270.0;  // moments from the middle to the upper edge
const float bends = 46.0;   // moments a line moves where another moment felt long
const float twists = 0.55;  // how far a ring turns
const float frays = 7.0;    // moments an s tears at its edge

const vec3 hues[voices] = vec3[](
    vec3(1.00, 0.20, 0.13), vec3(1.00, 0.58, 0.06), vec3(0.08, 0.84, 0.46),
    vec3(0.08, 0.42, 1.00), vec3(0.70, 0.20, 1.00));

vec4 moment(int voice, float age)
{
    if (age < 0.0) {
        return vec4(0.0); // not said yet
    }
    age = min(age, float(kept - 3));
    int whole = int(age);
    int newest = int(judged[0].x) + 2 * kept;
    return mix(moments[((newest - whole) % kept) * voices + voice],
        moments[((newest - whole - 1) % kept) * voices + voice], fract(age));
}

// The nearest moment, for what changes slowly.
vec4 about(int voice, float age)
{
    int whole = int(min(age, float(kept - 3)));
    return moments[((int(judged[0].x) + 2 * kept - whole) % kept) * voices + voice];
}

float grain(vec2 p)
{
    vec2 i = floor(p), f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    vec4 h = fract(sin(vec4(dot(i, vec2(127.1, 311.7)), dot(i + vec2(1, 0), vec2(127.1, 311.7)),
        dot(i + vec2(0, 1), vec2(127.1, 311.7)), dot(i + 1.0, vec2(127.1, 311.7)))) * 43758.5453);
    return mix(mix(h.x, h.y, f.x), mix(h.z, h.w, f.x), f.y) - 0.5;
}

void main()
{
    vec2 at = in_placed_pos.xy / 0.8284;

    // Each ring round the middle is one moment. It turns by how long that moment was to all of them.
    float ring = length(at) * reach;
    float felt = moment(0, ring).w;
    float turn = twists * felt * smoothstep(0.0, 90.0, ring);
    at = mat2(cos(turn), sin(turn), -sin(turn), cos(turn)) * at;

    vec2 age = abs(at) * reach;
    float below = smoothstep(0.004, -0.004, at.y);
    float rough = grain(at * 95.0);

    float height = 0.0, row = 0.0, column = 0.0, sure = 0.0;
    vec3 colour = vec3(0.0), rows = vec3(0.0), columns = vec3(0.0);
    for (int v = 0; v < voices; ++v) {
        // How far away a moment lies depends on the moment it is seen from.
        vec4 there = about(v, age.x), over = about(v, age.y);
        float across = abs(age.x + bends * over.z);
        float up = abs(age.y + bends * there.z);

        // Above, whoever follows leans over by as much as they are behind. Below, they are moved
        // to where they belong.
        float behind = judged[1 + v].x;
        across += mix(behind * age.y / reach, -behind, below);
        up += mix(behind * age.x / reach, -behind, below);

        vec4 a = moment(v, across + frays * about(v, max(across, 0.0)).y * rough);
        vec4 b = moment(v, up + frays * about(v, max(up, 0.0)).y * rough);
        a.x = min(a.x, 1.3);
        b.x = min(b.x, 1.3);

        height += a.x * b.x;
        colour += hues[v] * a.x * b.x;
        row += a.x;
        column += b.x;
        rows += hues[v] * a.x;
        columns += hues[v] * b.x;
        sure += judged[1 + v].y / float(voices);
    }

    // Threads between different voices, as strong as they were found to be one.
    float threads = max(row * column - height, 0.0) * sure * 0.35;
    colour += threads * mix(rows, columns, 0.5) / max(0.5 * (row + column), 0.2);
    height += threads;

    // Many at once pile up and do not burn out.
    colour /= 1.0 + 0.55 * height;
    float hill = height / (1.0 + 0.35 * height);

    vec2 slope = vec2(dFdx(hill), -dFdy(hill)) / max(fwidth(in_placed_pos.x), 1e-6) * 0.022;
    vec3 normal = normalize(vec3(-slope, 1.0));
    vec3 lamp = normalize(vec3(-0.5, 0.65, 0.55));
    float light = max(dot(normal, lamp), 0.0);
    float shine = pow(max(dot(reflect(-lamp, normal), vec3(0.0, 0.0, 1.0)), 0.0), 22.0);

    vec3 c = vec3(0.008, 0.010, 0.026) + 0.05 * (rows + columns) / (1.0 + 0.4 * (row + column));
    c += colour * (0.18 + 1.45 * light) * smoothstep(0.0, 0.3, height);
    c += shine * hill * vec3(0.9, 0.85, 0.75) * 0.35;
    c *= exp(-0.0024 * ring);

    c = c * (2.51 * c + 0.03) / (c * (2.43 * c + 0.59) + 0.14);
    out_color = vec4(c, 1.0);
}
