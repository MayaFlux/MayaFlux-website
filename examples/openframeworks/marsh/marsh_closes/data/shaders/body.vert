#version 460
#extension GL_GOOGLE_include_directive : require
#include "marsh.glsl"

// One body. It is round, and everything else about it is what it plays.

layout(location = 0) in vec3 in_position;

layout(std430, set = 1, binding = 2) readonly buffer Air { float air[]; }; // twelve places a horn
layout(std430, set = 1, binding = 3) readonly buffer Bores { vec4 bores[]; };

layout(location = 0) out vec3 out_place;
layout(location = 1) out vec3 out_normal;
layout(location = 2) out vec4 out_song; // how bright, how high, how stretched, how far air swings
layout(location = 3) out vec4 out_skin; // where on the skin, and how flawed this one is

float hash(float n)
{
    return fract(sin(n * 78.233 + 4.1) * 43758.5453);
}

// How hard the air swings at one place along a horn, from its mouth at 0 to its bell at 1.
float swing(int horn, float along)
{
    float at = clamp(along, 0.0, 1.0) * 11.0;
    int k = min(int(at), 10);
    return mix(air[12 * horn + k], air[12 * horn + k + 1], smoothstep(0.0, 1.0, at - float(k)));
}

// How far the skin stands out from a perfect ball, at one point of it.
float stands_out(vec3 p, vec3 axis, Body body)
{
    int horn = int(body.horn);
    float out_by = 0.0;

    // The body is the pipe. Where the air inside swings, the skin is pushed out.
    if (fract(body.horn) > 0.0) {
        out_by += 0.42 * swing(horn, 0.5 + 0.5 * p.z);
    }

    // A flawed one has the bulge and the dent of the pipe it is bad at, more on one side.
    if (body.flaw > 0.0) {
        vec4 bore = bores[horn];
        vec3 side = normalize(axis.zxy + vec3(0.0, 0.3, 0.0));
        float along = 0.5 + 0.5 * dot(p, axis);
        float bulge = exp(-13.0 * (along - bore.y) * (along - bore.y));
        float dent = exp(-18.0 * (along - bore.w) * (along - bore.w));
        float leans = smoothstep(-1.0, 1.0, dot(p, side));
        out_by += body.flaw * 0.15 * min(bore.x, 1.5) * bulge * leans;
        out_by -= body.flaw * (0.10 + 0.16 * bore.z) * dent * (1.0 - leans);
    }
    return out_by;
}

void main()
{
    Body body = bodies[gl_InstanceIndex];
    float who = float(gl_InstanceIndex);
    vec3 p = normalize(in_position);

    // Which way through the body its pipe runs.
    vec3 axis = vec3(hash(who) - 0.5, 0.35 * hash(who + 0.3), hash(who + 0.6) - 0.5);
    axis = normalize(axis);

    // Feel the skin a little to either side, so that light falls on it as it really is.
    vec3 pole = abs(p.y) < 0.9 ? vec3(0.0, 1.0, 0.0) : vec3(1.0, 0.0, 0.0);
    vec3 a = normalize(cross(p, pole)), b = cross(p, a);
    float here = stands_out(p, axis, body);
    float beside_a = stands_out(normalize(p + 0.02 * a), axis, body);
    float beside_b = stands_out(normalize(p + 0.02 * b), axis, body);
    vec3 facing = p - a * (beside_a - here) / 0.02 - b * (beside_b - here) / 0.02;
    p *= 1.0 + here;

    // The throat is the upper half, and a breath fills it.
    float throat = smoothstep(-0.2, 0.9, in_position.y);
    float full = body.glow;
    vec3 shape = vec3(1.0, 0.72, 1.15) * (1.0 + 0.75 * full * throat) * (1.0 + 0.1 * full);
    p *= shape;
    facing = normalize(facing / shape);

    // It lies any way round.
    float way = 6.2832 * hash(who + 0.9) + 0.9;
    mat2 turn = mat2(cos(way), sin(way), -sin(way), cos(way));
    p.xz = turn * p.xz;
    facing.xz = turn * facing.xz;

    float big = mix(0.17, 0.075, body.high);
    vec3 stands = vec3(body.at.x, 0.45 * big, body.at.y) + big * p;
    stands.y = max(stands.y, -0.01);

    out_place = stands;
    out_normal = facing;
    float swings = fract(body.horn) > 0.0 ? swing(int(body.horn), 0.5 + 0.5 * in_position.z) : 0.0;
    out_song = vec4(full, body.high, throat, swings);
    out_skin = vec4(in_position + 7.0 * hash(who), body.flaw);
    gl_Position = transform.projection * transform.view * vec4(stands, 1.0);
}
