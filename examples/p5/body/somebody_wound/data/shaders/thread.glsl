// The body as one thread, and what a fright does to it.

const float RING = 0.85;
const float THREAD = 0.118;
const int SINEWS = 7;

float since_(vec4 cell) { return -log(max(cell.y, 1e-7)); }

/** A fright tears a thread, a moment later. Then it lies open, and then it closes. */
float torn_by(vec4 cell)
{
    float since = since_(cell);
    return smoothstep(0.10, 1.1, since) * (1.0 - smoothstep(3.2, 7.4, since));
}

/** What the cells feel, that way out of the body. */
vec4 feels(vec3 way)
{
    vec2 at = cell_at(way, WIDTH) - 0.5;
    ivec2 corner = ivec2(floor(at));
    vec2 part = at - vec2(corner);
    vec4 sum = vec4(0.0);
    for (int k = 0; k < 4; ++k) {
        ivec2 step_ = ivec2(k & 1, k >> 1);
        int column = (corner.x + step_.x + int(WIDTH)) % int(WIDTH);
        int row = clamp(corner.y + step_.y, 0, int(SKIN) - 1);
        vec2 share = mix(1.0 - part, part, vec2(step_));
        sum += cells[row * int(WIDTH) + column] * share.x * share.y;
    }
    return sum;
}

/** How torn the thread is at a length of it. Those who know you were not afraid, and hold. */
float torn_at(float whole)
{
    vec2 at = cell_at(vec3(cos(whole), 0.0, sin(whole)), WIDTH);
    uint row = min(uint(at.y), SKIN - 1u) * WIDTH;
    uint left = uint(at.x) % WIDTH;
    return mix(torn_by(cells[row + left]), torn_by(cells[row + (left + 1u) % WIDTH]), fract(at.x));
}

/** The way out of the body at a length of the thread, on one side of it. */
vec3 way_at(float whole, float side)
{
    float up = 1.1 * sin(side);
    float there = whole + 0.35 * cos(side);
    return vec3(cos(up) * cos(there), sin(up), cos(up) * sin(there));
}

/** From a length of the thread, and a place in a cut through it, to where that is. */
vec3 lies_at(float whole, vec2 q, float torn, float now)
{
    float all = mod(whole * 6.0, 6.0 * TAU);
    float which = floor(all / (2.0 * TAU));
    float along = all - which * 2.0 * TAU;
    vec2 cut = middle(vec4(along, which, torn, now)) + q;
    return vec3((RING + cut.x) * cos(along), (RING + cut.x) * sin(along), cut.y);
}

/** A place on one of the seven sinews. Together and whole they are the thread, without a gap.
 * round_ goes once about it: first along the skin, and then through the inside. */
vec3 sinew_at(float whole, int sinew, float round_, vec4 hand, float now, out vec3 way,
    out vec4 cell, out float raw, out float torn)
{
    torn = torn_at(whole);
    float own = float(sinew) * 2.4 + 1.0;
    float apart = smoothstep(0.0, 0.30, torn);
    float a = (float(sinew) + 0.5) / float(SINEWS) * TAU + whole * 5.0;
    float half_ = TAU / float(SINEWS) * 0.5;
    float outside = clamp(round_ / 0.60, 0.0, 1.0);
    float side = a + (outside * 2.0 - 1.0) * half_;
    way = way_at(whole, side);
    cell = feels(way);

    // Whole, it is a slice of the thread.
    float knows = smoothstep(0.25, 0.95, cell.z);
    vec3 gap = way * 0.95 - hand.xyz;
    float out_ = length(skin(way, knows, cell.w, now)) + exp(-9.0 * dot(gap, gap)) * knows * 0.07;
    float in_ = clamp((round_ - 0.60) / 0.40, 0.0, 1.0);
    vec2 slice = vec2(cos(side), sin(side)) * THREAD * out_;
    if (in_ > 0.0) {
        float edge = in_ < 0.5 ? a + half_ : a - half_;
        slice = vec2(cos(edge), sin(edge)) * THREAD * out_ * abs(in_ * 2.0 - 1.0);
        if (in_ >= 0.5) {
            way = way_at(whole, edge);
            slice = vec2(cos(edge), sin(edge)) * THREAD * abs(in_ * 2.0 - 1.0)
                * (length(skin(way, smoothstep(0.25, 0.95, feels(way).z), feels(way).w, now)));
        }
    }

    // Torn, each has a middle of its own, and snaps in a place of its own.
    vec2 d = vec2(cos(a), sin(a));
    float snap =
        abs(fract(whole / TAU * 11.0 + 0.37 * float(sinew) + 0.10 * sin(whole * 3.0 + own)) - 0.5)
        * 2.0;
    float open_ = torn * (0.34 + 0.24 * sin(own * 3.0));
    float left = smoothstep(open_ - 0.02, open_ + 0.20, snap);
    float string =
        mod(float(sinew), 2.0) < 0.5 ? 0.05 : 0.0; // some hang on by a string, and some do not
    float b = a + (round_ < 0.60 ? (outside * 2.0 - 1.0) * 1.9 : 1.9 + in_ * (TAU - 3.8));
    float swell = 1.0 + 0.5 * sin(whole * 37.0 + own * 2.0) * torn;
    vec2 blob = vec2(cos(b), sin(b)) * THREAD * 0.40 * swell * (0.75 + 0.25 * out_);
    vec2 core = d * THREAD * 0.58;
    vec2 q = mix(slice - core, blob, apart) * mix(1.0, max(left, string), apart);

    // The loose ends fly furthest, and curl.
    float end_ = exp(-max(snap - open_, 0.0) * 7.0);
    float spread =
        1.0 + torn * (1.0 + 1.8 * end_) * (1.1 + 0.9 * sin(whole * 31.0 + own + now * 2.7));
    vec2 curl =
        vec2(cos(whole * 150.0 + own), sin(whole * 150.0 + own)) * 0.055 * torn * end_ * left;

    raw = apart
        * max(smoothstep(0.56, 0.66, round_) * smoothstep(1.02, 0.94, round_),
            1.0 - smoothstep(0.35, 1.0, left));
    return lies_at(whole, core * spread + curl + q, torn, now);
}
