#version 460

// Five voices, every moment against every other, on a sheet that they have folded. Now is where
// somebody speaks, and away from it is longer ago, both across and up. The sheet is then pushed
// and turned by what was sung, and by a hand, and it takes all of this with it.

layout(location = 2) in vec3 in_placed_pos;
layout(location = 0) out vec4 out_color;

const int voices = 5;
const int kept = 1024;

// for every moment and voice: x level, y hiss, z how open the sheet was, w how it turned
layout(std430, set = 1, binding = 0) readonly buffer Moments { vec4 moments[]; };

// How far each part of the sheet has been moved.
const ivec2 parts = ivec2(65, 37);
const vec2 size = vec2(2.0, 1.12); // from the middle to the edges
layout(std430, set = 1, binding = 1) readonly buffer Folds { vec2 folds[]; };

// First: the newest moment, and where the middle is. Then for every voice: how far behind another
// it is, how sure that is, and which part of the sheet it lies on.
layout(std430, set = 1, binding = 2) readonly buffer Judged { vec4 judged[]; };

const float reach = 270.0;  // moments from the middle to the upper edge
const float bends = 34.0;   // moments a line moves where another moment felt long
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

vec2 fold(ivec2 part)
{
    part = clamp(part, ivec2(0), parts - 1);
    return folds[part.y * parts.x + part.x];
}

// How far the sheet is moved at a place, smooth enough to be lit.
vec2 moved(vec2 at)
{
    vec2 p = (at / size * 0.5 + 0.5) * vec2(parts - 1) - 0.5;
    ivec2 i = ivec2(floor(p));
    vec2 f = fract(p), g = 1.0 - f;
    vec2 a = 0.5 * g * g, b = 0.5 + f * g, c = 0.5 * f * f;
    vec2 sum = vec2(0.0);
    for (int y = 0; y < 3; ++y) {
        for (int x = 0; x < 3; ++x) {
            vec2 w = vec2(x == 0 ? a.x : x == 1 ? b.x : c.x, y == 0 ? a.y : y == 1 ? b.y : c.y);
            sum += w.x * w.y * fold(i + ivec2(x, y));
        }
    }
    return sum;
}

void main()
{
    vec2 here = in_placed_pos.xy / 0.8284;

    // Which part of the sheet has come to lie here.
    vec2 part = here - moved(here);
    for (int i = 0; i < 3; ++i) {
        part = here - moved(part);
    }
    vec2 way = here - part;
    vec2 at = part - judged[0].zw;

    // Each ring round the middle is one moment. It turns by how the sheet was turned then.
    float ring = length(at) * reach;
    float felt = moment(0, ring).w;
    float turn = 1.15 * twists * felt * smoothstep(0.0, 90.0, ring);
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

        // It is strongest where it lies.
        vec2 from = part - judged[1 + v].zw;
        float near = 0.10 + 0.95 * exp(-dot(from, from) / 0.55);
        a.x *= near;
        b.x *= mix(near, 1.0, 0.5);

        height += a.x * b.x;
        colour += hues[v] * a.x * b.x * a.x * b.x; // the strongest keeps its colour
        row += a.x;
        column += b.x;
        rows += hues[v] * a.x;
        columns += hues[v] * b.x;
        sure += judged[1 + v].y / float(voices);
    }

    colour /= max(height, 0.02);

    // Threads between different voices, as strong as they were found to be one.
    float threads = max(row * column - height, 0.0) * sure * 0.22;
    colour += threads * mix(rows, columns, 0.5) / max(0.5 * (row + column), 0.2);
    height += threads;

    // The sheet itself, which is there before anybody has said anything.
    float broad = sin(part.x * 9.0 + 2.0 * sin(part.x * 2.3)) * sin(part.y * 7.0 + 1.0);
    float linen = 0.5 + 0.35 * broad + 0.15 * cos(part.x * 420.0) * cos(part.y * 420.0);

    // Many at once pile up and do not burn out.
    colour /= 1.0 + 0.55 * height;
    float hill = height / (1.0 + 0.35 * height) + 0.05 * linen;
    // Where it has been pushed it lies over itself.
    hill += 1.9 * dot(way, vec2(0.6, 0.8)) + 1.1 * length(way);

    vec2 slope = vec2(dFdx(hill), -dFdy(hill)) / max(fwidth(in_placed_pos.x), 1e-6) * 0.034;
    vec3 normal = normalize(vec3(-slope, 1.0));
    vec3 lamp = normalize(vec3(-0.5, 0.65, 0.55));
    float light = max(dot(normal, lamp), 0.0);
    float shine = pow(max(dot(reflect(-lamp, normal), vec3(0.0, 0.0, 1.0)), 0.0), 22.0);

    vec3 c = vec3(0.008, 0.010, 0.026) + 0.05 * (rows + columns) / (1.0 + 0.4 * (row + column));
    c += vec3(0.030, 0.026, 0.044) * linen * light * light * 2.0;
    c += 1.9 * colour * (0.20 + 1.45 * light) * smoothstep(0.0, 0.3, height);
    c += shine * hill * vec3(0.9, 0.85, 0.75) * 0.35;
    c *= exp(-0.0024 * ring);

    c = c * (2.51 * c + 0.03) / (c * (2.43 * c + 0.59) + 0.14);
    out_color = vec4(c, 1.0);
}
