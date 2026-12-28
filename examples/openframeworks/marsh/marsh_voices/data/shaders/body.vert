#version 460

// One body. It is round, and everything else about it is what it plays.

layout(location = 0) in vec3 in_position;

layout(set = 0, binding = 0) uniform RenderTransformBlock {
    mat4 view;
    mat4 projection;
    mat4 geometry;
} transform;

// What the program tells every shader, once a frame.
//   0          you: where you stand, where you look, how fast you go
//   1          the marsh: its temper, the time, how closed in you are, how many live here
//   2  to 19   the air in the six horns, twelve places along each
//   20 to 25   the bulge and the dent of the pipe each horn is bad at
//   26 onward  every body, two at a time: where, how bright, how high; then how it moves,
//              how flawed it is, and which horn it is, with a half added while it plays
layout(std430, set = 1, binding = 0) readonly buffer Marsh { vec4 told[]; };

layout(location = 0) out vec3 out_place;
layout(location = 1) out vec3 out_normal;
layout(location = 2) out vec4 out_song; // how bright, how high, how stretched, how far air swings
layout(location = 3) out vec4 out_skin; // where on the skin, and how flawed this one is

float hash(float n)
{
    return fract(sin(n * 78.233 + 4.1) * 43758.5453);
}

// How hard the air swings at one place along a horn, from its mouth at 0 to its bell at 1.
float air(int horn, float along)
{
    float at = clamp(along, 0.0, 1.0) * 11.0;
    int k = min(int(at), 10);
    float here = told[2 + 3 * horn + k / 4][k % 4];
    float next = told[2 + 3 * horn + (k + 1) / 4][(k + 1) % 4];
    return mix(here, next, smoothstep(0.0, 1.0, at - float(k)));
}

// How far the skin stands out from a perfect ball, at one point of it.
float stands_out(vec3 p, vec3 axis, vec4 how, float plays)
{
    int horn = int(how.w);
    float out_by = 0.0;

    // The body is the pipe. Where the air inside swings, the skin is pushed out.
    if (plays > 0.0) {
        out_by += 0.42 * air(horn, 0.5 + 0.5 * p.z);
    }

    // A flawed one has the bulge and the dent of the pipe it is bad at, more on one side.
    if (how.z > 0.0) {
        vec4 bore = told[20 + horn];
        vec3 side = normalize(axis.zxy + vec3(0.0, 0.3, 0.0));
        float along = 0.5 + 0.5 * dot(p, axis);
        float bulge = exp(-13.0 * (along - bore.y) * (along - bore.y));
        float dent = exp(-18.0 * (along - bore.w) * (along - bore.w));
        float leans = smoothstep(-1.0, 1.0, dot(p, side));
        out_by += how.z * 0.15 * min(bore.x, 1.5) * bulge * leans;
        out_by -= how.z * (0.10 + 0.16 * bore.z) * dent * (1.0 - leans);
    }
    return out_by;
}

void main()
{
    vec4 body = told[26 + 2 * gl_InstanceIndex];
    vec4 how = told[27 + 2 * gl_InstanceIndex];
    float who = float(gl_InstanceIndex);
    float plays = fract(how.w) * 2.0;
    vec3 p = normalize(in_position);

    // Which way through the body its pipe runs.
    vec3 axis = vec3(hash(who) - 0.5, 0.35 * hash(who + 0.3), hash(who + 0.6) - 0.5);
    axis = normalize(axis);

    // Feel the skin a little to either side, so that light falls on it as it really is.
    vec3 pole = abs(p.y) < 0.9 ? vec3(0.0, 1.0, 0.0) : vec3(1.0, 0.0, 0.0);
    vec3 a = normalize(cross(p, pole)), b = cross(p, a);
    float here = stands_out(p, axis, how, plays);
    float beside_a = stands_out(normalize(p + 0.02 * a), axis, how, plays);
    float beside_b = stands_out(normalize(p + 0.02 * b), axis, how, plays);
    vec3 facing = p - a * (beside_a - here) / 0.02 - b * (beside_b - here) / 0.02;
    p *= 1.0 + here;

    // The throat is the upper half, and a breath fills it.
    float throat = smoothstep(-0.2, 0.9, in_position.y);
    float full = body.z;
    vec3 shape = vec3(1.0, 0.72, 1.15) * (1.0 + 0.75 * full * throat) * (1.0 + 0.1 * full);
    p *= shape;
    facing = normalize(facing / shape);

    // It lies any way round.
    float way = 6.2832 * hash(who + 0.9) + 0.9;
    mat2 turn = mat2(cos(way), sin(way), -sin(way), cos(way));
    p.xz = turn * p.xz;
    facing.xz = turn * facing.xz;

    float big = mix(0.17, 0.075, body.w);
    vec3 place = vec3(body.x, 0.45 * big, -body.y) + big * p;
    place.y = max(place.y, -0.01);

    out_place = place;
    out_normal = facing;
    float swings = plays > 0.0 ? air(int(how.w), 0.5 + 0.5 * in_position.z) : 0.0;
    out_song = vec4(full, body.w, throat, swings);
    out_skin = vec4(in_position + 7.0 * hash(who), how.z);
    gl_Position = transform.projection * transform.view * vec4(place, 1.0);
}
