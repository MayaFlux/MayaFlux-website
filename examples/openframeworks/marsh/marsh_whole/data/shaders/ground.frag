#version 460
#extension GL_GOOGLE_include_directive : require
#include "marsh.glsl"

// Wet ground at night. It has no light of its own: it shows who is singing.

layout(location = 0) in vec3 in_place;
layout(location = 0) out vec4 out_color;

void main()
{
    vec3 look = in_place - eye();
    float away = length(look);
    look /= away;
    vec2 p = in_place.xz;
    float temper = place.temper;

    // The slope of the mud, felt over a wider step further away.
    float h = mud(p), fine = 0.02 + 0.004 * away;
    vec2 slope = vec2(mud(p + vec2(fine, 0.0)) - h, mud(p + vec2(0.0, fine)) - h) / fine;

    // Low places hold water, which is flat and mirrors.
    float water = smoothstep(0.50, 0.40, h);
    slope *= (0.55 + 0.75 * temper) * (1.0 - water);
    vec3 n = normalize(vec3(-slope.x, 1.0, -slope.y));

    // Whatever moves in the dark still moves the water, and so does whoever sings in it.
    vec2 stirred = vec2(0.0);
    if (water > 0.01 && away < 12.0) {
        for (int i = 0; i < int(place.bodies); ++i) {
            vec2 from = p - bodies[i].at;
            float d = length(from) + 0.001;
            if (d > 1.6) {
                continue;
            }
            float speed = length(bodies[i].speed);
            float ring = min(speed, 0.9) * sin(34.0 * d - 40.0 * speed) * exp(-2.6 * d);
            ring += 0.30 * bodies[i].glow * sin(60.0 * d - 9.0 * place.seconds) * exp(-3.4 * d);
            stirred += from / d * ring;
        }
        n = normalize(n + 0.34 * water * vec3(stirred.x, 0.0, stirred.y));
    }
    vec3 back = reflect(look, n);
    float shine = 0.05 + 0.95 * pow(1.0 - max(dot(n, -look), 0.0), 4.0);
    shine *= mix(0.05, 0.9, water);

    vec3 c = vec3(0.0);
    for (int i = 0; i < int(place.bodies); ++i) {
        Body body = bodies[i];
        if (body.glow < 0.004) {
            continue;
        }
        vec3 to = vec3(body.at.x, 0.12, body.at.y) - in_place;
        float d2 = dot(to, to);

        // On the mud its light falls off quickly. In the water it is seen as in a mirror.
        float lands = 0.075 * max(dot(n, normalize(to)), 0.0) / (0.03 + d2);
        float beside = length(cross(back, to));
        float mirrored = dot(back, to) > 0.0 ? exp(-beside * beside / (0.012 + 0.0016 * d2)) : 0.0;
        c += colour_of(body.high) * body.glow
            * (lands * mix(0.55, 0.10, water) + 1.3 * shine * mirrored);
    }

    // A little of the night, and more of it where the water is disturbed.
    c += vec3(0.006, 0.010, 0.018) * (0.4 + 0.6 * h);
    c += vec3(0.02, 0.035, 0.06) * shine * (1.0 + 2.2 * length(stirred));
    c *= mix(1.0, 0.72 + 0.28 * water, temper);

    out_color = seen(c, away);
}
