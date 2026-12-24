#version 460

layout(location = 0) in vec3 frag_position;
layout(location = 1) flat in vec3 eye;

layout(set = 0, binding = 1, std430) readonly buffer Ink { vec4 ink[]; };

layout(push_constant) uniform PC {
    uint width;
    uint height;
    uint depth;
    uint max_steps;
    float bounds_min_x;
    float bounds_min_y;
    float bounds_min_z;
    float step_scale;
    float cell_size_x;
    float cell_size_y;
    float cell_size_z;
    float density_scale;
} pc;

layout(location = 0) out vec4 out_color;

const float TALL = 0.17;
const float GRAIN = 0.10;
const vec3 GREY = vec3(0.33);
const vec3 KEY = normalize(vec3(-0.65, 0.55, 0.52));
const vec3 FILL = normalize(vec3(0.7, -0.3, 0.65));
const float HEADROOM = 1.2;
const int STEPS = 72;
const int HALVINGS = 6;
const vec2 SLOPE_REACH = vec2(1.2, 3.5);
const int SHADOW_STEPS = 28;
const float SHADOW_STRIDE = 0.011;
const float SHADOW_LIFT = 0.55;
const float SHADOW_HARD = 26.0;
const vec2 SHADOW_SPREAD = vec2(0.4, 0.12);
const int AROUND = 8;
const float EIGHTH_TURN = 0.785398;
const float HOLLOW_REACH = 7.0;
const float HOLLOW_DARK = 7.2;
const float HOLLOW_FLOOR = 0.25;
const float AMBIENT = 0.12;
const float KEY_STRENGTH = 1.35;
const float FILL_STRENGTH = 0.28;
const float GLOSS_TIGHT = 90.0;
const float SHEEN_TIGHT = 22.0;
const vec3 GLOSS_LIGHT = 0.55 * vec3(1.0, 0.95, 0.86);
const vec3 SHEEN_LIGHT = 0.06 * vec3(0.35, 0.5, 0.75);

vec2 low() { return vec2(pc.bounds_min_x, pc.bounds_min_y); }
vec2 span() { return vec2(float(pc.width) * pc.cell_size_x, float(pc.height) * pc.cell_size_y); }

vec4 cell(ivec2 c)
{
    c = clamp(c, ivec2(0), ivec2(pc.width, pc.height) - 1);
    return ink[uint(c.y) * pc.width + uint(c.x)];
}

vec4 sample_ink(vec2 at)
{
    vec2 q = (at - low()) / vec2(pc.cell_size_x, pc.cell_size_y) - 0.5;
    ivec2 b = ivec2(floor(q));
    vec2 f = q - vec2(b);
    return mix(mix(cell(b), cell(b + ivec2(1, 0)), f.x),
        mix(cell(b + ivec2(0, 1)), cell(b + ivec2(1, 1)), f.x), f.y);
}

float rise(vec2 at)
{
    vec4 s = sample_ink(at);
    return TALL * (s.a + GRAIN * dot(s.rgb, GREY));
}

vec3 normal_at(vec2 at, float reach)
{
    float dx = rise(at + vec2(reach, 0.0)) - rise(at - vec2(reach, 0.0));
    float dy = rise(at + vec2(0.0, reach)) - rise(at - vec2(0.0, reach));
    return normalize(vec3(-dx, -dy, 2.0 * reach));
}

void main()
{
    vec3 way = normalize(frag_position - eye);
    float top = pc.bounds_min_z + TALL * HEADROOM;
    float enter = max((top - eye.z) / way.z, 0.0);
    float leave = (pc.bounds_min_z - eye.z) / way.z;
    if (leave <= enter) {
        discard;
    }

    float before = enter;
    float hit = -1.0;
    for (int i = 1; i <= STEPS; ++i) {
        float t = mix(enter, leave, float(i) / float(STEPS));
        vec3 p = eye + way * t;
        if (p.z - pc.bounds_min_z <= rise(p.xy)) {
            float lo = before;
            float hi = t;
            for (int k = 0; k < HALVINGS; ++k) {
                float mid = 0.5 * (lo + hi);
                vec3 m = eye + way * mid;
                if (m.z - pc.bounds_min_z <= rise(m.xy)) {
                    hi = mid;
                } else {
                    lo = mid;
                }
            }
            hit = hi;
            break;
        }
        before = t;
    }
    if (hit < 0.0) {
        hit = leave;
    }

    vec3 p = eye + way * hit;
    vec2 inside = (p.xy - low()) / span();
    if (any(lessThan(inside, vec2(0.0))) || any(greaterThan(inside, vec2(1.0)))) {
        discard;
    }

    float cellw = pc.cell_size_x;
    vec3 n = normalize(normal_at(p.xy, SLOPE_REACH.x * cellw)
        + normal_at(p.xy, SLOPE_REACH.y * cellw));
    vec3 colour = sample_ink(p.xy).rgb;
    float height = p.z - pc.bounds_min_z;

    float shade = 1.0;
    for (int i = 1; i <= SHADOW_STEPS; ++i) {
        float t = SHADOW_STRIDE * float(i);
        float over = height + KEY.z * t - rise(p.xy + KEY.xy * t);
        float spread = SHADOW_SPREAD.x + float(i) * SHADOW_SPREAD.y;
        shade = min(shade, clamp(SHADOW_LIFT + SHADOW_HARD * over / spread, 0.0, 1.0));
    }

    float around = 0.0;
    for (int k = 0; k < AROUND; ++k) {
        float a = EIGHTH_TURN * float(k);
        around += max(rise(p.xy + HOLLOW_REACH * cellw * vec2(cos(a), sin(a))) - height, 0.0);
    }
    float open = clamp(1.0 - HOLLOW_DARK * around / float(AROUND) / TALL, HOLLOW_FLOOR, 1.0);

    float key = max(dot(n, KEY), 0.0) * shade;
    float fill = max(dot(n, FILL), 0.0);
    vec3 view = -way;
    float gloss = pow(max(dot(n, normalize(KEY + view)), 0.0), GLOSS_TIGHT) * shade;
    float sheen = pow(max(dot(n, normalize(FILL + view)), 0.0), SHEEN_TIGHT);

    vec3 lit = colour * (AMBIENT * open + KEY_STRENGTH * key + FILL_STRENGTH * fill * open)
        + GLOSS_LIGHT * gloss + SHEEN_LIGHT * sheen;
    out_color = vec4(lit, 1.0);
}
