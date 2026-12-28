#version 460

// Lays one thread of the cloth.
//
// The card is handed a single straight thread and 684 places to lay it. This
// runs for every point of every thread. It asks the sheet how high the cloth is
// there, and whether it is torn or sewn, and moves the point to where it belongs.


// ---------------------------------------------------------------------------
// What comes in
// ---------------------------------------------------------------------------

// A point of the straight thread: x runs along it, y and z go round it.
layout(location = 0) in vec3 in_position;

layout(set = 0, binding = 0) uniform RenderTransformBlock {
    mat4 view;
    mat4 projection;
    mat4 geometry;
} transform;

// Where each thread lies in the flat cloth.
layout(std430, set = 0, binding = 1) readonly buffer Places {
    mat4 places[];
};

// The sheet itself, the same numbers that are heard. For every place:
//   x  how high it is
//   y  whether it was sewn
//   z  how strong the thread to the place below is, 0 when torn
//   w  whether a tear or a seam is near
layout(std430, set = 1, binding = 0) readonly buffer Weave {
    vec4 weave[];
};


// ---------------------------------------------------------------------------
// What goes on to the fragment shader
// ---------------------------------------------------------------------------

layout(location = 0) out vec3 out_place;
layout(location = 1) out vec3 out_normal;

// x how far along the thread, y how far round it, z which thread it is
layout(location = 2) out vec3 out_thread;

// x which side of a tear, y whether there is one, z how loose, w red cord or not
layout(location = 3) out vec4 out_rift;

// x how much front light the fold takes, y how deep it lies between the others
layout(location = 4) out vec2 out_shade;

// How much of the room behind comes through the fold.
layout(location = 5) out float out_glow;


// ---------------------------------------------------------------------------
// Numbers to change
// ---------------------------------------------------------------------------

const ivec2 size = ivec2(74, 42);     // places in the sheet, its held edges included
const vec2 span = vec2(3.5, 1.96);    // how large it hangs in the room
const vec2 cell = span / vec2(size - 1);

const float lift = 0.6;               // how far a height stands out
const float threads = 6.0;            // threads between two places
const float pi = 3.14159265;


// ---------------------------------------------------------------------------
// Small helpers
// ---------------------------------------------------------------------------

// The sheet at a place. Outside it, the nearest place on its edge.
vec4 at(ivec2 n)
{
    n = clamp(n, ivec2(0), size - 1);
    return weave[n.y * size.x + n.x];
}

// A number between 0 and 1 that is always the same for the same n.
float hash(float n)
{
    return fract(sin(n * 91.345) * 47453.5453);
}

// A line that wanders smoothly between -0.5 and 0.5.
float wander(float x)
{
    float i = floor(x);
    float f = fract(x);
    return mix(hash(i), hash(i + 1.0), f * f * (3.0 - 2.0 * f)) - 0.5;
}

// How high the sheet is between its places.
float height(vec2 g)
{
    ivec2 n = ivec2(floor(g));
    vec2 f = fract(g);

    return mix(
        mix(at(n).x, at(n + ivec2(1, 0)).x, f.x),
        mix(at(n + ivec2(0, 1)).x, at(n + ivec2(1, 1)).x, f.x),
        f.y);
}


void main()
{
    // -----------------------------------------------------------------------
    // 1. Which thread is this, and where in the cloth is this point of it?
    // -----------------------------------------------------------------------

    mat4 laid = places[gl_InstanceIndex];
    vec2 flat_ = (laid * vec4(in_position.x, 0.0, 0.0, 1.0)).xy;
    vec2 way = normalize(laid[0].xy);

    bool upright = abs(way.y) > 0.5;
    float id = float(gl_InstanceIndex);

    // Counted in places of the sheet, and the place nearest to it.
    vec2 g = flat_ * vec2(size - 1);
    ivec2 n = ivec2(round(g));

    // Most of the cloth has no tear near it and can skip the search below.
    bool whole = at(n).w < 0.5;


    // -----------------------------------------------------------------------
    // 2. Is there a tear or a seam here, and where does it run?
    // -----------------------------------------------------------------------

    // The sheet only knows which threads between two places are broken, which
    // makes a staircase. Averaging the ones near by turns it into a line.
    float line = 0.0;
    float weight = 0.0;
    float all = 0.0;

    float seam = 99.0;
    float stitches = 0.0;
    float sewn = 0.0;

    for (int x = -4; x <= 4 && !whole; ++x) {
        float dx = float(n.x + x) - g.x;
        float wx = exp(-0.16 * dx * dx);
        all += wx;

        for (int y = -3; y <= 2; ++y) {
            vec4 near = at(n + ivec2(x, y));

            // A thread between two rows sits half way between them.
            float mid = float(n.y + y) + 0.5;
            float dy = mid - g.y;
            float w = wx * exp(-1.6 * dy * dy);

            if (near.z < 0.5) {
                line += w * mid;
                weight += w;
            } else if (near.y > 0.5) {
                float s = wx * exp(-5.0 * dy * dy);
                sewn += s * mid;
                stitches += s;
            }
        }
    }

    bool torn = weight > 1e-5;
    line = torn ? line / weight : -99.0;

    // Near its two ends a tear is closed, and in between it is ragged.
    float open = clamp(weight / max(all, 1e-4) * 6.0, 0.0, 1.0);
    line += open * (0.55 * wander(0.45 * g.x + line) + 0.22 * wander(2.3 * g.x));

    // Above it, below it, or no tear at all.
    float side = !torn ? 0.0 : g.y < line ? -1.0 : 1.0;

    if (stitches > 1e-4) {
        seam = g.y - sewn / stitches;
    }


    // -----------------------------------------------------------------------
    // 3. What does the tear do to this thread?
    // -----------------------------------------------------------------------

    float loose = 0.0;

    if (torn) {
        float away = abs(g.y - line);

        if (upright) {
            // It crossed the tear, so it has parted, and each end stops where it
            // likes. Points beyond the end are drawn back to it.
            float end = open * (0.04 + 0.75 * pow(hash(id + 31.0 * side), 2.0));
            if (away < end) {
                g.y = line + side * end;
                away = end;
            }
            loose = open * (1.0 - smoothstep(0.0, 1.0, away - end + 0.05));
        } else {
            // It ran along the tear. Most of those at the edge are pulled out,
            // and the rest have little left to hold them.
            loose = 0.7 * open * (1.0 - smoothstep(0.0, 0.7, away));
            if (away < 0.45 * open && hash(id) < 0.7) {
                side = 0.0;
            }
        }
    }


    // -----------------------------------------------------------------------
    // 4. How high is the cloth here, and which way does it slope?
    // -----------------------------------------------------------------------

    // Fit a small flat plane through the places round this point, the near ones
    // counting most. Places on the other side of a tear are left out, which is
    // what lets the two sides move apart.
    n = ivec2(round(g));

    float s0 = 1e-4;
    float sx = 0.0;
    float sy = 0.0;
    float sxx = 0.3;
    float syy = 0.3;
    float sxy = 0.0;

    float h = 0.0;
    float hx = 0.0;
    float hy = 0.0;

    for (int x = -2; x <= 2; ++x) {
        // Where this column itself is broken, if it is.
        float own = -99.0;
        float near = 1.6;
        for (int y = -3; y <= 2 && torn; ++y) {
            float mid = float(n.y + y) + 0.5;
            if (at(n + ivec2(x, y)).z < 0.5 && abs(mid - line) < near) {
                near = abs(mid - line);
                own = mid;
            }
        }

        for (int y = -2; y <= 2; ++y) {
            ivec2 k = n + ivec2(x, y);

            // Outside the sheet.
            if (k.x < 0 || k.y < 0 || k.x >= size.x || k.y >= size.y) {
                continue;
            }

            // On the other side of the tear.
            if (own > 0.0 && (float(k.y) < own ? -1.0 : 1.0) != side) {
                continue;
            }

            vec2 d = vec2(k) - g;
            float w = exp(-0.75 * dot(d, d));
            float v = weave[k.y * size.x + k.x].x;

            s0 += w;
            sx += w * d.x;
            sy += w * d.y;
            sxx += w * d.x * d.x;
            syy += w * d.y * d.y;
            sxy += w * d.x * d.y;

            h += w * v;
            hx += w * d.x * v;
            hy += w * d.y * v;
        }
    }

    // x is the height, y the slope across, z the slope down.
    vec3 plane = inverse(mat3(s0, sx, sy, sx, sxx, sxy, sy, sxy, syy)) * vec3(h, hx, hy);

    // Nothing on this side to hold on to: the thread is not drawn here.
    if (s0 < 0.12) {
        side = 0.0;
        torn = true;
    }


    // -----------------------------------------------------------------------
    // 5. Put it in the room
    // -----------------------------------------------------------------------

    // Out of the cloth, along the thread, and to the side of it.
    vec3 normal = normalize(vec3(-lift * plane.y / cell.x, lift * plane.z / cell.y, 1.0));
    vec3 along = upright
        ? vec3(0.0, -cell.y, lift * plane.z)
        : vec3(cell.x, 0.0, lift * plane.y);
    along = normalize(along);
    vec3 beside = normalize(cross(normal, along));

    vec3 place = vec3(
        (g.x / float(size.x - 1) - 0.5) * span.x,
        (0.5 - g.y / float(size.y - 1)) * span.y,
        lift * plane.x);


    // -----------------------------------------------------------------------
    // 6. Is it in the shadow of a fold?
    // -----------------------------------------------------------------------

    // The front light comes low from the left. Walk towards it, and see whether
    // the cloth stands in the way.
    vec3 toward = normalize(vec3(-0.85, 0.5, 0.42));
    float lit = 1.0;

    for (int i = 1; i <= 7; ++i) {
        float reach = 0.022 * float(i * i) + 0.03 * float(i);
        vec3 p = place + reach * toward;

        vec2 q = vec2(p.x / span.x + 0.5, 0.5 - p.y / span.y) * vec2(size - 1);
        if (any(lessThan(q, vec2(0.0))) || any(greaterThan(q, vec2(size - 1)))) {
            break;
        }

        // Wandering a little gives the shadow a ragged edge, like the tear's.
        float ragged = 1.5 * wander(0.7 * q.x + 0.3 * float(i)) + 0.5 * wander(4.1 * q.x);
        lit = min(lit, 1.0 + 4.0 * (p.z - lift * height(q + vec2(0.0, ragged))) / (0.12 + reach));
    }


    // -----------------------------------------------------------------------
    // 7. Weave it: over one, under the next
    // -----------------------------------------------------------------------

    vec2 t = g * threads;
    float over = cos(pi * (t.x - 0.5)) * cos(pi * (t.y - 0.5)) * (upright ? 1.0 : -1.0);

    float pitch = cell.x / threads;       // from one thread to the next
    float run = upright ? t.y : t.x;      // how far along this one

    // No thread is even, and none lies quite straight.
    float girth = pitch * (0.47
        + 0.09 * wander(0.13 * run + 17.0 * id)
        + 0.05 * wander(0.9 * run + 5.0 * id));
    place += normal * pitch * 0.26 * over * (1.0 - loose);
    place += beside * pitch * 0.22 * wander(0.21 * run + 9.0 * id);


    // -----------------------------------------------------------------------
    // 8. Nothing holds a loose end, so it curls
    // -----------------------------------------------------------------------

    vec2 stray = vec2(hash(id + 3.0 * side), hash(id + 7.0 * side)) - 0.5;

    place += loose * loose * (
        beside * cell.x * (1.0 * stray.x + 0.6 * wander(0.35 * run + id))
        + normal * cell.x * (1.6 * stray.y + 0.3));

    if (!upright) {
        place.y += loose * side * cell.y * 0.5 * wander(0.12 * run + 3.0 * id);
    }


    // -----------------------------------------------------------------------
    // 9. Where it was sewn, every fourth upright thread is the red cord
    // -----------------------------------------------------------------------

    bool cord = upright && abs(seam) < 0.62 && mod(id, 4.0) < 1.0;

    if (cord) {
        // Thicker, on top of the others, and slanted.
        girth *= 2.1;
        place += normal * pitch * (1.5 - 2.6 * seam * seam) + beside * pitch * 2.4 * seam;
    }

    // The repair stands a little proud of the cloth.
    place += normal * 0.010 * exp(-5.0 * seam * seam);


    // -----------------------------------------------------------------------
    // 10. Give it its roundness, and hand it on
    // -----------------------------------------------------------------------

    vec2 ring = normalize(in_position.yz);
    vec3 round_ = normalize(beside * ring.x + normal * ring.y);

    out_place = place + girth * (beside * ring.x + normal * ring.y * (cord ? 1.0 : 0.8));
    out_normal = round_;
    out_thread = vec3(run, atan(ring.y, ring.x) / pi, id);
    out_rift = vec4(side, torn ? 1.0 : 0.0, loose, cord ? 1.0 : 0.0);

    // The lamp in the room behind.
    vec3 lamp = vec3(0.75, 0.55, -1.1) - place;
    out_glow = pow(max(dot(normalize(lamp), -normal), 0.0), 2.0) / (0.3 + 0.7 * dot(lamp, lamp));

    float fold = clamp(0.12 + 1.55 * dot(normal, toward), 0.0, 1.5);
    out_shade = vec2(
        clamp(lit, 0.0, 1.0) * fold,
        cord ? 1.0 : clamp(0.55 + 0.30 * over + 0.35 * ring.y + loose, 0.0, 1.0));

    gl_Position = transform.projection * transform.view * vec4(out_place, 1.0);
}
