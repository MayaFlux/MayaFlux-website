#version 460
#extension GL_GOOGLE_include_directive : require
#include "marsh.glsl"

// One blade of reed. It stands on the mud, leans with the wind, and gives way to whoever is near.

layout(location = 0) in vec3 in_position;

layout(location = 0) out vec3 out_place;
layout(location = 1) out vec3 out_light;

void main()
{
    float who = float(gl_InstanceIndex);
    float t = place.seconds, up = in_position.y;

    // Reeds grow in clumps: a few hundred places, and forty blades round each.
    float clump = floor(who / 40.0);
    vec2 middle = 34.0 * (vec2(hash(vec2(clump, 3.1)), hash(vec2(clump, 8.7))) - 0.5);
    float round = 6.2832 * hash(vec2(who, 1.7)), out_by = 0.55 * sqrt(hash(vec2(who, 5.3)));
    vec2 root = middle + out_by * vec2(cos(round), sin(round));
    float tall = mix(0.35, 1.25, hash(vec2(clump, 2.2))) * mix(0.55, 1.0, hash(vec2(who, 9.1)));
    tall *= smoothstep(0.40, 0.47, mud(root));

    // They lean outwards, and the wind crosses all of them.
    vec2 own = vec2(hash(vec2(who, 4.4)), hash(vec2(who, 6.6))) - 0.5;
    vec2 lean = 0.35 * (root - middle) + 0.10 * own;
    float gust = noise(0.35 * root + vec2(0.5 * t, 0.2 * t));
    lean += vec2(0.30, 0.12) * gust + 0.03 * sin(2.3 * t + 0.7 * who);

    // They part for you, and close again behind you.
    vec2 from = root - place.at;
    float near = length(from) + 0.001;
    lean += 0.9 * from / near * exp(-1.3 * near * near);
    tall *= smoothstep(0.35, 1.1, near);

    float thin = 0.0075 * (1.0 - 0.85 * up);
    vec3 stands = vec3(root.x, 0.0, root.y);
    stands.xz += lean * tall * up * up + thin * in_position.xz;
    stands.y = tall * up * (1.0 - 0.25 * dot(lean, lean) * up);

    // They are dark. A singer close by catches them, more from the side it is on.
    vec3 light = vec3(0.0), skin = normalize(vec3(in_position.x + 0.001, 0.0, in_position.z));
    for (int i = 0; i < int(place.bodies); ++i) {
        if (bodies[i].glow < 0.02) {
            continue;
        }
        vec3 to = vec3(bodies[i].at.x, 0.12, bodies[i].at.y) - stands;
        float d2 = dot(to, to);
        float faces = 0.45 + 0.55 * max(dot(skin, normalize(to)), 0.0);
        light += colour_of(bodies[i].high) * bodies[i].glow * faces * 0.05 / (0.05 + d2);
    }
    out_place = stands;
    out_light = light + vec3(0.004, 0.007, 0.011) * (0.3 + up);
    gl_Position = transform.projection * transform.view * vec4(stands, 1.0);
}
