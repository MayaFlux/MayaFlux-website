#version 460

layout(location = 0) in vec3 in_position; ///< One thread: x along it, y and z round it

layout(set = 0, binding = 0) uniform RenderTransformBlock { mat4 view; mat4 projection; mat4 geometry; } transform;
layout(std430, set = 0, binding = 1) readonly buffer Places { mat4 places[]; };

// The sheet itself, the same numbers that are heard: how high, whether it was sewn, how strong the thread below, whether a tear or a seam is near.
layout(std430, set = 1, binding = 0) readonly buffer Weave { vec4 weave[]; };

layout(location = 0) out vec3 out_place;
layout(location = 1) out vec3 out_normal;
layout(location = 2) out vec3 out_thread; ///< along it, round it, which one
layout(location = 3) out vec4 out_rift; ///< which side of a tear, whether there is one, how loose it is here, whether it is the red cord
layout(location = 4) out vec2 out_shade; ///< how much front light the fold takes, how deep the thread lies between the others
layout(location = 5) out float out_glow; ///< how much of the room behind comes through the fold

const ivec2 size = ivec2(74, 42);
const vec2 span = vec2(3.5, 1.96);
const vec2 cell = span / vec2(size - 1);
const float lift = 0.6;
const float threads = 6.0; ///< to a cell
const float pi = 3.14159265;

vec4 at(ivec2 n) { n = clamp(n, ivec2(0), size - 1); return weave[n.y * size.x + n.x]; }

float hash(float n) { return fract(sin(n * 91.345) * 47453.5453); }
float wander(float x) { float i = floor(x), f = fract(x); return mix(hash(i), hash(i + 1.0), f * f * (3.0 - 2.0 * f)) - 0.5; }

float height(vec2 g)
{
    ivec2 n = ivec2(floor(g));
    vec2 f = fract(g);
    return mix(mix(at(n).x, at(n + ivec2(1, 0)).x, f.x), mix(at(n + ivec2(0, 1)).x, at(n + ivec2(1, 1)).x, f.x), f.y);
}

void main()
{
    // Its place in the weave: threads lie flat in a frame of one by one, some along it and some across.
    mat4 laid = places[gl_InstanceIndex];
    vec2 flat_ = (laid * vec4(in_position.x, 0.0, 0.0, 1.0)).xy;
    vec2 way = normalize(laid[0].xy);
    bool upright = abs(way.y) > 0.5;
    float id = float(gl_InstanceIndex);
    vec2 g = flat_ * vec2(size - 1);
    ivec2 n = ivec2(round(g));
    bool whole = at(n).w < 0.5;

    // Where the tear runs here: the broken places near by, averaged into one line. A seam goes to the nearest.
    float line = 0.0, weight = 0.0, all = 0.0, seam = 99.0, stitches = 0.0, sewn = 0.0;
    for (int x = -4; x <= 4 && !whole; ++x) {
        float dx = float(n.x + x) - g.x, wx = exp(-0.16 * dx * dx);
        all += wx;
        for (int y = -3; y <= 2; ++y) {
            vec4 near = at(n + ivec2(x, y));
            float mid = float(n.y + y) + 0.5, dy = mid - g.y, w = wx * exp(-1.6 * dy * dy);
            if (near.z < 0.5) { line += w * mid; weight += w; }
            else if (near.y > 0.5) { float s = wx * exp(-5.0 * dy * dy); sewn += s * mid; stitches += s; }
        }
    }
    bool torn = weight > 1e-5;
    line = torn ? line / weight : -99.0;
    float open = clamp(weight / max(all, 1e-4) * 6.0, 0.0, 1.0);
    line += open * (0.55 * wander(0.45 * g.x + line) + 0.22 * wander(2.3 * g.x));
    float side = !torn ? 0.0 : g.y < line ? -1.0 : 1.0;
    if (stitches > 1e-4) seam = g.y - sewn / stitches;

    // A thread across the tear ends where it likes. What is left over is drawn back to its end.
    float loose = 0.0;
    if (torn) {
        float away = abs(g.y - line);
        if (upright) {
            float end = open * (0.04 + 0.75 * pow(hash(id + 31.0 * side), 2.0));
            if (away < end) { g.y = line + side * end; away = end; }
            loose = open * (1.0 - smoothstep(0.0, 1.0, away - end + 0.05));
        } else {
            loose = 0.7 * open * (1.0 - smoothstep(0.0, 0.7, away));
            if (away < 0.45 * open && hash(id) < 0.7) side = 0.0; // most of those along it are pulled out
        }
    }

    // A plane through the places on this side of it.
    n = ivec2(round(g));
    float s0 = 1e-4, sx = 0.0, sy = 0.0, sxx = 0.3, syy = 0.3, sxy = 0.0, h = 0.0, hx = 0.0, hy = 0.0;
    for (int x = -2; x <= 2; ++x) {
        float own = -99.0, near = 1.6; // this column's own break, the one nearest the line
        for (int y = -3; y <= 2 && torn; ++y) {
            float mid = float(n.y + y) + 0.5;
            if (at(n + ivec2(x, y)).z < 0.5 && abs(mid - line) < near) { near = abs(mid - line); own = mid; }
        }
        for (int y = -2; y <= 2; ++y) {
            ivec2 k = n + ivec2(x, y);
            if (k.x < 0 || k.y < 0 || k.x >= size.x || k.y >= size.y) continue;
            if (own > 0.0 && (float(k.y) < own ? -1.0 : 1.0) != side) continue;
            vec2 d = vec2(k) - g;
            float w = exp(-0.75 * dot(d, d)), v = weave[k.y * size.x + k.x].x;
            s0 += w; sx += w * d.x; sy += w * d.y; sxx += w * d.x * d.x; syy += w * d.y * d.y; sxy += w * d.x * d.y;
            h += w * v; hx += w * d.x * v; hy += w * d.y * v;
        }
    }
    vec3 plane = inverse(mat3(s0, sx, sy, sx, sxx, sxy, sy, sxy, syy)) * vec3(h, hx, hy);
    if (s0 < 0.12) { side = 0.0; torn = true; }

    vec3 normal = normalize(vec3(-lift * plane.y / cell.x, lift * plane.z / cell.y, 1.0));
    vec3 along = upright ? vec3(0.0, -cell.y, lift * plane.z) : vec3(cell.x, 0.0, lift * plane.y);
    along = normalize(along);
    vec3 beside = normalize(cross(normal, along));
    vec3 place = vec3((g.x / float(size.x - 1) - 0.5) * span.x, (0.5 - g.y / float(size.y - 1)) * span.y, lift * plane.x);

    // The front light comes low from the left, so a fold throws a shadow over what lies behind it.
    vec3 toward = normalize(vec3(-0.85, 0.5, 0.42));
    float lit = 1.0;
    for (int i = 1; i <= 7; ++i) {
        float reach = 0.022 * float(i * i) + 0.03 * float(i);
        vec3 p = place + reach * toward;
        vec2 q = vec2(p.x / span.x + 0.5, 0.5 - p.y / span.y) * vec2(size - 1);
        if (any(lessThan(q, vec2(0.0))) || any(greaterThan(q, vec2(size - 1)))) break;
        float ragged = 1.5 * wander(0.7 * q.x + 0.3 * float(i)) + 0.5 * wander(4.1 * q.x);
        lit = min(lit, 1.0 + 4.0 * (p.z - lift * height(q + vec2(0.0, ragged))) / (0.12 + reach));
    }

    // Over one, under the next, and no thread is even.
    vec2 t = g * threads;
    float over = cos(pi * (t.x - 0.5)) * cos(pi * (t.y - 0.5)) * (upright ? 1.0 : -1.0);
    float pitch = cell.x / threads;
    float run = upright ? t.y : t.x;
    float girth = pitch * (0.47 + 0.09 * wander(0.13 * run + 17.0 * id) + 0.05 * wander(0.9 * run + 5.0 * id));
    place += normal * pitch * 0.26 * over * (1.0 - loose);
    place += beside * pitch * 0.22 * wander(0.21 * run + 9.0 * id);

    // Nothing holds a loose end, so it curls.
    vec2 stray = vec2(hash(id + 3.0 * side), hash(id + 7.0 * side)) - 0.5;
    place += loose * loose * (beside * cell.x * (1.0 * stray.x + 0.6 * wander(0.35 * run + id)) + normal * cell.x * (1.6 * stray.y + 0.3));
    if (!upright) place.y += loose * side * cell.y * 0.5 * wander(0.12 * run + 3.0 * id);

    // Where it was sewn, every fourth thread is the red cord: thicker, on top, and slanted.
    bool cord = upright && abs(seam) < 0.62 && mod(id, 4.0) < 1.0;
    if (cord) {
        girth *= 2.1;
        place += normal * pitch * (1.5 - 2.6 * seam * seam) + beside * pitch * 2.4 * seam;
    }
    place += normal * 0.010 * exp(-5.0 * seam * seam);

    vec2 ring = normalize(in_position.yz);
    vec3 round_ = normalize(beside * ring.x + normal * ring.y);
    out_place = place + girth * (beside * ring.x + normal * ring.y * (cord ? 1.0 : 0.8));
    out_normal = round_;
    out_thread = vec3(run, atan(ring.y, ring.x) / pi, id);
    out_rift = vec4(side, torn ? 1.0 : 0.0, loose, cord ? 1.0 : 0.0);
    vec3 lamp = vec3(0.75, 0.55, -1.1) - place;
    out_glow = pow(max(dot(normalize(lamp), -normal), 0.0), 2.0) / (0.3 + 0.7 * dot(lamp, lamp));
    float fold = clamp(0.12 + 1.55 * dot(normal, toward), 0.0, 1.5);
    out_shade = vec2(clamp(lit, 0.0, 1.0) * fold, cord ? 1.0 : clamp(0.55 + 0.30 * over + 0.35 * ring.y + loose, 0.0, 1.0));
    gl_Position = transform.projection * transform.view * vec4(out_place, 1.0);
}
