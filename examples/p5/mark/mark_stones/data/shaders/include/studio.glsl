// The place the stones stand in: a pale floor, a dark room, and two bright windows. And where every stone is.

layout(set = 0, binding = 0) uniform View {
    mat4 view;
    mat4 projection;
    mat4 geometry;
};
layout(set = 1, binding = 0, std430) readonly buffer Places { vec4 places[]; };
layout(set = 1, binding = 1, std430) readonly buffer Cuts { vec4 cuts[]; };

const vec3 SUN = normalize(vec3(-0.55, 0.80, 0.42));

vec3 eye() { return (inverse(view) * vec4(0.0, 0.0, 0.0, 1.0)).xyz; }

vec3 turn(vec4 q, vec3 p) { return p + 2.0 * cross(q.xyz, cross(q.xyz, p) + q.w * p); }
vec3 back(vec4 q, vec3 p) { return turn(vec4(-q.xyz, q.w), p); }

float window_(vec3 ray, vec3 at, vec2 size)
{
    vec3 n = normalize(at);
    vec3 right = normalize(cross(vec3(0.0, 1.0, 0.0), n));
    vec3 up = cross(n, right);
    float front = dot(ray, n);
    vec2 p = vec2(dot(ray, right), dot(ray, up)) / max(front, 1e-3);
    vec2 edge = smoothstep(size + 0.05, size - 0.05, abs(p));
    return front > 0.0 ? edge.x * edge.y : 0.0;
}

/** The floor and the walls. */
vec3 walls(vec3 from, vec3 ray)
{
    vec3 wall = mix(vec3(0.085, 0.095, 0.125), vec3(0.010, 0.012, 0.020), smoothstep(-0.02, 0.60, ray.y));
    if (ray.y < 0.0) {
        vec2 p = from.xz - ray.xz * max(from.y, 0.0) / min(ray.y, -1e-4);
        float off = length(p);
        vec3 ground = vec3(0.66, 0.65, 0.63) * (0.10 + 1.02 * exp(-off * off * 0.20));
        wall = mix(ground, wall, smoothstep(2.0, 7.0, off));
    }
    return wall;
}

/** What a stone sees: the windows as well, which are behind you or above. */
vec3 room(vec3 from, vec3 ray)
{
    vec3 wall = walls(from, ray);
    wall += vec3(5.5, 5.2, 4.7) * window_(ray, vec3(-0.75, 0.70, 0.45), vec2(0.34, 0.50));
    wall += vec3(1.5, 2.0, 2.9) * window_(ray, vec3(0.95, 0.35, -0.35), vec2(0.14, 0.75));
    return wall;
}

/** The colour of a stone: what its glass takes from the light on the way. */
vec3 takes(float stone)
{
    if (stone == 118.0)
        return vec3(1.2, 17.0, 14.0);
    float h = fract(stone * 0.618034);
    return mix(vec3(8.5, 4.6, 1.4), vec3(4.6, 7.0, 1.6), h) * mix(0.45, 1.25, fract(stone * 0.381966));
}
