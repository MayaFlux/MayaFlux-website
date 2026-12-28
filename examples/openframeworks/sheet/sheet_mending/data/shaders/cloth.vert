#version 460

layout(location = 0) in vec3 in_position;
layout(location = 3) in vec2 in_uv;

layout(set = 0, binding = 0) uniform RenderTransformBlock { mat4 view; mat4 projection; mat4 geometry; } transform;

// The sheet itself, the same numbers that are heard: how high, whether it was sewn, how strong the thread below, how fast.
layout(std430, set = 1, binding = 0) readonly buffer Weave { vec4 weave[]; };

layout(location = 0) out vec3 out_place;
layout(location = 1) out vec3 out_normal;
layout(location = 2) out vec2 out_grid;
layout(location = 3) out vec4 out_rift; ///< which side of a tear, whether there is one, how far it is, how far a seam is
layout(location = 4) out vec2 out_strain;

const ivec2 size = ivec2(74, 42);
const vec2 span = vec2(3.5, 1.96);

vec4 at(ivec2 n) { n = clamp(n, ivec2(0), size - 1); return weave[n.y * size.x + n.x]; }

float hash(float n) { return fract(sin(n * 91.345) * 47453.5453); }
float wander(float x) { float i = floor(x), f = fract(x); return mix(hash(i), hash(i + 1.0), f * f * (3.0 - 2.0 * f)) - 0.5; }

void main()
{
    vec2 g = in_uv * vec2(size - 1);
    ivec2 n = ivec2(round(g));

    // Where the tear runs here: the broken threads near by, averaged into one line.
    float line = 0.0, weight = 0.0, all = 0.0, seam = 0.0, stitches = 0.0;
    for (int x = -4; x <= 4; ++x) {
        float dx = float(n.x + x) - g.x, wx = exp(-0.16 * dx * dx);
        all += wx;
        for (int y = -3; y <= 2; ++y) {
            vec4 cell = at(n + ivec2(x, y));
            float mid = float(n.y + y) + 0.5, dy = mid - g.y, w = wx * exp(-0.9 * dy * dy);
            if (cell.z < 0.5) { line += w * mid; weight += w; }
            else if (cell.y > 0.5) { seam += w * mid; stitches += w; }
        }
    }
    bool torn = weight > 1e-4;
    line = torn ? line / weight : -99.0;
    float open = clamp(weight / all * 6.0, 0.0, 1.0);
    line += open * (0.55 * wander(0.45 * g.x + line) + 0.22 * wander(2.3 * g.x) + 0.08 * wander(9.0 * g.x));
    float side = !torn ? 0.0 : g.y < line ? -1.0 : 1.0;

    // A plane through the places on this side of it.
    float s0 = 0.0, sx = 0.0, sy = 0.0, sxx = 0.0, syy = 0.0, sxy = 0.0, h = 0.0, hx = 0.0, hy = 0.0, quick = 0.0;
    for (int x = -2; x <= 2; ++x) {
        // This column's own break, the one nearest the line.
        float own = -99.0, near = 1.6;
        for (int y = -3; y <= 2 && torn; ++y) {
            float mid = float(n.y + y) + 0.5;
            if (at(n + ivec2(x, y)).z < 0.5 && abs(mid - line) < near) { near = abs(mid - line); own = mid; }
        }
        for (int y = -3; y <= 3; ++y) {
            ivec2 k = n + ivec2(x, y);
            if (k.x < 0 || k.y < 0 || k.x >= size.x || k.y >= size.y) continue;
            if (own > 0.0 && (float(k.y) < own ? -1.0 : 1.0) != side) continue;
            vec2 d = vec2(k) - g;
            vec4 cell = at(k);
            float w = exp(-0.75 * dot(d, d));
            s0 += w; sx += w * d.x; sy += w * d.y; sxx += w * d.x * d.x; syy += w * d.y * d.y; sxy += w * d.x * d.y;
            h += w * cell.x; hx += w * d.x * cell.x; hy += w * d.y * cell.x; quick += w * abs(cell.w);
        }
    }
    // Where few places are left to lean on, it lies flatter instead of guessing.
    mat3 m = mat3(s0 + 1e-4, sx, sy, sx, sxx + 0.3, sxy, sy, sxy, syy + 0.3);
    vec3 plane = inverse(m) * vec3(h, hx, hy);
    if (s0 < 0.12) { side = 0.0; torn = true; }

    vec2 cell = span / vec2(size - 1);
    float lift = 0.6;
    out_place = vec3((in_uv.x - 0.5) * span.x, (0.5 - in_uv.y) * span.y, lift * plane.x);
    out_normal = normalize(vec3(-lift * plane.y / cell.x, lift * plane.z / cell.y, 1.0));
    out_grid = g;
    out_rift = vec4(side, torn ? 1.0 : 0.0, torn ? (g.y - line) / max(open, 0.05) : 99.0,
        stitches > 0.25 * all ? g.y - seam / stitches : 99.0);
    out_strain = vec2(length(plane.yz), quick / max(s0, 1e-4));
    gl_Position = transform.projection * transform.view * vec4(out_place, 1.0);
}
