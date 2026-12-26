#version 460
layout(location = 0) in vec3 in_position;
layout(location = 1) in vec3 in_color;
layout(location = 3) in vec2 in_uv;

layout(set = 0, binding = 0) uniform RenderTransformBlock {
    mat4 view;
    mat4 projection;
    mat4 geometry;
} pc;

/** What the controls ask of the sheet, and which face this draw is. */
layout(push_constant) uniform Shape {
    float fold;
    float across;
    float crumple;
    float melt;
    float scatter;
    float wind_x;
    float wind_y;
    float time;
    float side;
    float head;
} shape;

layout(location = 1) out vec2 out_uv;
layout(location = 2) out float out_read;
layout(location = 7) out vec3 out_normal;

const vec2 CREASE = vec2(0.3, 0.38);
const float ROUND = 0.22;
const float MOST = 2.7;
const float FLOOR = -1.25;

/** Turn what lies past a crease toward the eye, through a rounded bend. */
void crease(inout float along, inout float out_, float at, float angle)
{
    float past = along - at;
    if (past <= 0.0 || angle < 0.001) {
        return;
    }
    float radius = ROUND / angle;
    float turned = min(past / radius, angle);
    float beyond = max(past - ROUND, 0.0);
    float lift = out_;
    along = at + radius * sin(turned) + beyond * cos(turned) - lift * sin(turned);
    out_ = radius * (1.0 - cos(turned)) + beyond * sin(turned) + lift * cos(turned);
}

float ridge(vec2 p)
{
    return abs(sin(p.x * 2.1 + sin(p.y * 1.7))) + abs(sin(p.y * 2.9 - p.x * 1.3)) - 1.2;
}

/** Where a point of the flat sheet is now. */
vec3 bent(vec2 p)
{
    vec3 q = vec3(p, 0.0);
    float c = shape.crumple;
    q.z += c * 0.3 * ridge(p * 2.3) + c * 0.1 * ridge(p.yx * 6.1 + 2.0);
    q.xy += c * 0.14 * vec2(ridge(p.yx * 2.7 + 3.1), ridge(p * 3.1 + 7.7));
    q.xy *= 1.0 - 0.35 * c;

    crease(q.y, q.z, CREASE.y, shape.across * MOST);
    crease(q.x, q.z, CREASE.x, shape.fold * MOST);

    float low = clamp((1.0 - p.y) * 0.5, 0.0, 1.0);
    float drip = 0.5 + 0.5 * sin(p.x * 7.0) * sin(p.x * 3.1 + 1.3);
    q.y -= shape.melt * low * low * (0.7 + 1.3 * drip);
    float under = FLOOR - q.y;
    if (under > 0.0) {
        q.z += under * 0.8;
        q.x *= 1.0 + under * 0.25;
        q.y = FLOOR - under * 0.06;
    }

    vec2 wind = vec2(shape.wind_x, shape.wind_y);
    float blow = length(wind);
    if (blow > 0.001) {
        float wave = sin(dot(p, wind / blow) * 4.5 - shape.time * 6.0);
        q.z += blow * 0.2 * wave * (0.35 + low);
        q.xy += wind * 0.12 * (0.3 + low);
    }
    return q;
}

vec3 turned_about(vec3 v, vec3 axis, float angle)
{
    float c = cos(angle);
    return v * c + cross(axis, v) * sin(angle) + axis * dot(axis, v) * (1.0 - c);
}

/** Three numbers for a piece, the same on the card as in the program. */
vec3 dice(vec2 cell)
{
    vec3 p = fract(vec3(cell.xyx) * vec3(0.1031, 0.1030, 0.0973));
    p += dot(p, p.yxz + 33.33);
    return fract((p.xxy + p.yzz) * p.zyx);
}

/**
 * The two faces share their points, set a hair apart, so the nearer one is
 * the one seen and the one picked. The back reads its image mirrored.
 */
void main()
{
    vec2 p = in_position.xy;
    vec3 at = bent(p);
    vec3 east = bent(p + vec2(0.004, 0.0)) - at;
    vec3 north = bent(p + vec2(0.0, 0.004)) - at;
    vec3 normal = normalize(cross(east, north));

    if (shape.scatter > 0.001) {
        vec2 home = in_color.xy;
        vec3 middle = bent(home);
        vec3 chance = dice(home);
        vec3 axis = normalize(chance - 0.5);
        float spin = shape.scatter * 7.0 * (chance.z - 0.5);
        vec3 thrown = vec3(home * 0.8, 0.0) + (chance - 0.5) * vec3(1.6, 1.6, 2.4);
        vec3 fly = middle + shape.scatter * thrown;
        at = fly + turned_about(at - middle, axis, spin);
        normal = turned_about(normal, axis, spin);
    }

    at += normal * shape.side * 0.004;
    gl_Position = pc.projection * pc.view * pc.geometry * vec4(at, 1.0);
    out_uv = vec2(shape.side > 0.0 ? in_uv.x : 1.0 - in_uv.x, in_uv.y);
    out_normal = normal * shape.side;
    out_read = 1.0 - smoothstep(0.0, 0.07, abs(at.x - shape.head));
}
