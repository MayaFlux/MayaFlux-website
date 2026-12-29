#version 460

// The last seconds against themselves. The middle is now, and away from it is longer ago, both
// across and up. A knot is two moments at which the same voice was speaking.
//
// Above the middle is what was heard. Below it every voice is moved by as much as it was found to
// follow the first one, so what belongs together falls into one place.

layout(location = 2) in vec3 in_placed_pos;
layout(location = 0) out vec4 out_color;

const int voices = 5;
const int kept = 1024;

// x level, y how fast it changes, for every moment and voice
layout(std430, set = 1, binding = 0) readonly buffer Moments { vec4 moments[]; };

// first: newest place, how much they are one, moments so far. Then for every voice: how far
// behind it is, how sure that is.
layout(std430, set = 1, binding = 1) readonly buffer Judged { vec4 judged[]; };

const vec3 hues[voices] = vec3[](
    vec3(1.00, 0.24, 0.16), vec3(1.00, 0.62, 0.10), vec3(0.16, 0.88, 0.50),
    vec3(0.12, 0.50, 1.00), vec3(0.72, 0.28, 1.00));

float level(int voice, float age)
{
    if (age < 0.0) {
        return 0.0; // not said yet
    }
    age = min(age, float(kept - 3));
    int whole = int(age);
    int newest = int(judged[0].x) + 2 * kept;
    float a = moments[((newest - whole) % kept) * voices + voice].x;
    float b = moments[((newest - whole - 1) % kept) * voices + voice].x;
    return min(mix(a, b, fract(age)), 1.4);
}

void main()
{
    vec2 at = in_placed_pos.xy / 0.8284;
    vec2 age = abs(at) * 270.0;
    float below = smoothstep(0.004, -0.004, at.y);

    float height = 0.0, high_x = 0.0, high_y = 0.0;
    vec3 colour = vec3(0.0);
    float row = 0.0, column = 0.0;
    vec3 rows = vec3(0.0), columns = vec3(0.0);

    for (int v = 0; v < voices; ++v) {
        float moved = below * judged[1 + v].x;
        float a = level(v, age.x - moved), ax = level(v, age.x - moved + 1.5);
        float b = level(v, age.y - moved), by = level(v, age.y - moved + 1.5);
        height += a * b;
        high_x += ax * b;
        high_y += a * by;
        colour += hues[v] * a * b;
        row += a;
        column += b;
        rows += hues[v] * a;
        columns += hues[v] * b;
    }

    // Threads between different voices, as strong as they were found to be one.
    float sure = 0.0;
    for (int v = 0; v < voices; ++v) {
        sure += judged[1 + v].y / float(voices);
    }
    float cross_ = max(row * column - height, 0.0) * sure * 0.35;
    colour += cross_ * mix(rows, columns, 0.5) / max(0.5 * (row + column), 0.2);
    height += cross_;

    vec2 slope = vec2(high_x, high_y) + cross_ - height;
    vec3 normal = normalize(vec3(-slope * sign(at) * 7.0, 1.0));
    vec3 lamp = normalize(vec3(-0.5, 0.65, 0.55));
    float light = max(dot(normal, lamp), 0.0);
    float shine = pow(max(dot(reflect(-lamp, normal), vec3(0.0, 0.0, 1.0)), 0.0), 24.0);

    // The cloth all of it is woven into: every moment leaves a faint line of its own.
    vec3 c = vec3(0.010, 0.012, 0.030) + 0.045 * (rows + columns);
    c += colour * (0.35 + 1.1 * light) * smoothstep(0.0, 0.25, height);
    c += shine * height * vec3(0.9, 0.85, 0.75) * 0.5;
    c *= exp(-0.0022 * max(age.x, age.y));

    c = c * (2.51 * c + 0.03) / (c * (2.43 * c + 0.59) + 0.14);
    out_color = vec4(c, 1.0);
}
