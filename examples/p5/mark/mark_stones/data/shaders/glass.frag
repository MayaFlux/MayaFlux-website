#version 460
#extension GL_GOOGLE_include_directive : enable
#include "include/studio.glsl"

// The light goes into the stone, bends, is thrown back by the faces from within, and comes out somewhere else.

layout(location = 0) in vec3 inside;
layout(location = 1) flat in vec3 face;
layout(location = 2) flat in uint which;
layout(location = 3) flat in vec3 looks;
layout(location = 0) out vec4 colour;

const int TURNS = 6;

float mirrors(float facing, float bends)
{
    float least = (bends - 1.0) / (bends + 1.0);
    least *= least;
    return least + (1.0 - least) * pow(1.0 - clamp(facing, 0.0, 1.0), 5.0);
}

/** Follows one colour of light through the stone. */
vec3 through(vec3 ray, float bends, vec4 place, vec4 turned, vec3 glass, bool whole)
{
    uint first = uint(cuts[which].x);
    uint count = uint(cuts[which].y);
    vec3 p = inside;
    vec3 d = refract(ray, face, 1.0 / bends);
    vec3 left = vec3(1.0);
    vec3 sum = vec3(0.0);
    for (int n = 0; n < TURNS; ++n) {
        float away = 1e9;
        vec3 wall = face;
        for (uint k = 0u; k < count; ++k) {
            vec4 cut = cuts[first + k];
            float towards = dot(d, cut.xyz);
            float t = (cut.w - dot(p, cut.xyz)) / towards;
            if (towards > 1e-5 && t > 1e-5 && t < away) {
                away = t;
                wall = cut.xyz;
            }
        }
        if (away > 1e8)
            break;
        p += d * away;
        left *= exp(-glass * away * place.w);
        vec3 out_ = refract(d, -wall, bends);
        float kept = dot(out_, out_) > 0.0 ? mirrors(dot(out_, wall), bends) : 1.0;
        if (kept < 1.0) {
            vec3 goes = turn(turned, out_);
            vec3 seen = room(place.xyz + turn(turned, p) * place.w, goes);
            // A stone that still stands has the others behind it.
            if (whole)
                seen = mix(seen, exp(-glass * 0.35) * 0.35, 0.8 * smoothstep(0.1, 0.9, -turn(turned, vec3(0.0, 1.0, 0.0)).y * goes.y - dot(turn(turned, vec3(0.0, 1.0, 0.0)).xz, goes.xz)));
            sum += left * (1.0 - kept) * seen;
        }
        left *= kept;
        if (max(left.r, max(left.g, left.b)) < 0.01)
            break;
        d = reflect(d, wall);
    }
    return sum + left * 0.05;
}

void main()
{
    vec4 place = places[2u * which];
    vec4 turned = places[2u * which + 1u];
    vec3 glass = takes(cuts[which].z);
    bool whole = which == 0u || cuts[which].z != cuts[which - 1u].z;
    if (!whole)
        glass *= 3.2; // a piece is small, and keeps the colour of its stone
    vec3 ray = normalize(inside - looks);

    // Red bends least and blue most, so an edge has colours.
    vec3 r = through(ray, 1.52, place, turned, glass, whole);
    vec3 b = through(ray, 1.57, place, turned, glass, whole);
    vec3 within = vec3(r.r, 0.5 * (r.g + b.g), b.b);

    vec3 bright = room(place.xyz, turn(turned, reflect(ray, face)));
    colour = vec4(mix(within, bright, mirrors(-dot(ray, face), 1.55)), 1.0);
}
