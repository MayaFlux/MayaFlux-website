#version 460

layout(location = 0) in vec3 frag_position;
layout(location = 1) flat in vec3 eye;
layout(location = 2) in vec4 frag_clip;
layout(location = 3) flat in mat4 from_clip;

layout(set = 0, binding = 29) uniform sampler2D scene_depth;
layout(set = 0, binding = 1, std430) readonly buffer Life { vec4 life[]; };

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

const vec3 KEY = normalize(vec3(-0.6, 0.7, 0.45));
const float EDGE = 0.22;
const float FAINT = 0.002;

/** The colour of each kind, matching soften.comp, to tell from a blend which surface to wear. */
const vec3 KIND[4] = vec3[4](vec3(0.66, 0.60, 0.70), vec3(0.80, 0.07, 0.05),
    vec3(0.98, 0.64, 0.02), vec3(0.09, 0.24, 0.30));
const float TELL = 14.0;
const float BUMP_FREQUENCY = 34.0;
const float CELL_FREQUENCY = 17.0;
const float RIDGE_FREQUENCY = 80.0;
const vec3 RELIEF = vec3(0.011, 0.016, 0.008);
const float SLOPE_STEP = 0.004;
const float STRIDE = 0.6;
const int HALVINGS = 6;
const int SHADOW_STEPS = 9;
const float SHADOW_STRIDE = 1.2;
const float SHADOW_DEPTH = 0.45;
const int HOLLOW_STEPS = 4;
const float HOLLOW_STRIDE = 1.6;
const float HOLLOW_DEPTH = 0.28;
const float AMBIENT = 0.22;
const float KEY_STRENGTH = 1.35;
const vec4 SHINE = vec4(0.16, 0.38, 0.04, 0.20);
const vec4 TIGHT = vec4(30.0, 70.0, 8.0, 24.0);

float hash(vec3 p)
{
    return fract(sin(dot(p, vec3(127.1, 311.7, 74.7))) * 43758.5453);
}

float noise(vec3 p)
{
    vec3 c = floor(p);
    vec3 f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    float v[8];
    for (int i = 0; i < 8; ++i) {
        v[i] = hash(c + vec3(i & 1, (i >> 1) & 1, (i >> 2) & 1));
    }
    return mix(mix(mix(v[0], v[1], f.x), mix(v[2], v[3], f.x), f.y),
        mix(mix(v[4], v[5], f.x), mix(v[6], v[7], f.x), f.y), f.z);
}

/** How far a point is from the seam between the two nearest scattered centres. */
float seam(vec3 p)
{
    vec3 c = floor(p);
    float first = 8.0;
    float second = 8.0;
    for (int z = -1; z <= 1; ++z) {
        for (int y = -1; y <= 1; ++y) {
            for (int x = -1; x <= 1; ++x) {
                vec3 q = c + vec3(x, y, z);
                vec3 at = q + vec3(hash(q), hash(q + 17.0), hash(q + 41.0));
                float d = distance(p, at);
                if (d < first) {
                    second = first;
                    first = d;
                } else {
                    second = min(second, d);
                }
            }
        }
    }
    return second - first;
}

/** Lichen cells, pulled out of shape and of two sizes, so no two scales match. */
float scales(vec3 p)
{
    vec3 warp = vec3(noise(p * 11.0), noise(p * 11.0 + 5.0), noise(p * 11.0 + 11.0)) - 0.5;
    vec3 q = p * CELL_FREQUENCY + warp * 1.7;
    float broad = smoothstep(0.0, 0.30, seam(q * 0.75));
    float small = smoothstep(0.0, 0.34, seam(q * 1.9 + 7.0));
    return mix(broad, small, smoothstep(0.35, 0.65, noise(p * 6.0 + 3.0)));
}

/** Fine bumps for fingers, cracked cells for crust, ridges for plates, weighted by kind. */
float relief(vec3 p, vec4 worn)
{
    float height = 0.0;
    if (worn.y > 0.02) {
        height += worn.y * RELIEF.x * noise(p * BUMP_FREQUENCY);
    }
    if (worn.z > 0.02) {
        height += worn.z * RELIEF.y * (0.7 * scales(p) + 0.45 * noise(p * 48.0));
    }
    if (worn.w > 0.02) {
        float bent = p.y + 0.06 * noise(p * 5.0);
        height += worn.w * RELIEF.z * abs(sin(bent * RIDGE_FREQUENCY));
    }
    return height;
}

vec4 cell(ivec3 c)
{
    c = clamp(c, ivec3(0), ivec3(pc.width, pc.height, pc.depth) - 1);
    return life[(uint(c.z) * pc.height + uint(c.y)) * pc.width + uint(c.x)];
}

/** Density and colour between cell centres, both already softened over their neighbours. */
vec4 sample_body(vec3 q)
{
    q -= 0.5;
    ivec3 b = ivec3(floor(q));
    vec3 f = q - vec3(b);
    vec4 x00 = mix(cell(b), cell(b + ivec3(1, 0, 0)), f.x);
    vec4 x10 = mix(cell(b + ivec3(0, 1, 0)), cell(b + ivec3(1, 1, 0)), f.x);
    vec4 x01 = mix(cell(b + ivec3(0, 0, 1)), cell(b + ivec3(1, 0, 1)), f.x);
    vec4 x11 = mix(cell(b + ivec3(0, 1, 1)), cell(b + ivec3(1, 1, 1)), f.x);
    return mix(mix(x00, x10, f.y), mix(x01, x11, f.y), f.z);
}

float amount(vec3 q)
{
    return sample_body(q).x;
}

void main()
{
    vec3 low = vec3(pc.bounds_min_x, pc.bounds_min_y, pc.bounds_min_z);
    float h = pc.cell_size_x;
    vec3 high = low + vec3(pc.width, pc.height, pc.depth) * h;

    vec3 way = normalize(frag_position - eye);
    vec3 a = (low - eye) / way;
    vec3 b = (high - eye) / way;
    vec3 lo = min(a, b);
    vec3 hi = max(a, b);
    float enter = max(max(lo.x, lo.y), max(lo.z, 0.0));
    float leave = min(min(hi.x, hi.y), hi.z);

    ivec2 texel = min(ivec2(gl_FragCoord.xy), textureSize(scene_depth, 0) - 1);
    float depth = texelFetch(scene_depth, texel, 0).r;
    if (depth < 1.0) {
        vec4 wall = from_clip * vec4(frag_clip.xy / frag_clip.w, depth, 1.0);
        leave = min(leave, dot(wall.xyz / wall.w - eye, way));
    }

    float stride = STRIDE * h;
    float hit = -1.0;
    for (float t = enter; t < leave; t += stride) {
        vec3 q = (eye + way * t - low) / h;
        if (cell(ivec3(q)).x <= FAINT) {
            continue;
        }
        if (amount(q) > EDGE) {
            float near = t - stride;
            float far = t;
            for (int k = 0; k < HALVINGS; ++k) {
                float mid = 0.5 * (near + far);
                if (amount((eye + way * mid - low) / h) > EDGE) {
                    far = mid;
                } else {
                    near = mid;
                }
            }
            hit = far;
            break;
        }
    }
    if (hit < 0.0) {
        discard;
    }

    vec3 q = (eye + way * hit - low) / h;
    const float e = 1.0;
    vec3 n = -vec3(amount(q + vec3(e, 0, 0)) - amount(q - vec3(e, 0, 0)),
        amount(q + vec3(0, e, 0)) - amount(q - vec3(0, e, 0)),
        amount(q + vec3(0, 0, e)) - amount(q - vec3(0, 0, e)));
    n = normalize(n - way * 1.0e-4);

    float shade = 1.0;
    for (int i = 1; i <= SHADOW_STEPS; ++i) {
        shade *= 1.0 - SHADOW_DEPTH * amount(q + KEY * (SHADOW_STRIDE * float(i)) + n);
    }
    float open = 1.0;
    for (int i = 1; i <= HOLLOW_STEPS; ++i) {
        open *= 1.0 - HOLLOW_DEPTH * amount(q + n * (HOLLOW_STRIDE * float(i)));
    }

    vec3 colour = sample_body(q - n * 0.3).yzw;
    vec3 hue = normalize(colour + 1.0e-4);
    vec4 worn;
    for (int i = 0; i < 4; ++i) {
        vec3 apart = hue - normalize(KIND[i]);
        worn[i] = exp(-TELL * dot(apart, apart));
    }
    worn /= max(dot(worn, vec4(1.0)), 1.0e-4);

    vec3 at = eye + way * hit;
    float here = relief(at, worn);
    vec3 slope = vec3(relief(at + vec3(SLOPE_STEP, 0.0, 0.0), worn),
        relief(at + vec3(0.0, SLOPE_STEP, 0.0), worn),
        relief(at + vec3(0.0, 0.0, SLOPE_STEP), worn)) - here;
    slope /= SLOPE_STEP;
    n = normalize(n - (slope - n * dot(slope, n)));

    float crack = 1.0 - worn.z * (1.0 - scales(at)) * 0.28;
    crack *= 1.0 + worn.z * (noise(at * 26.0) - 0.5) * 0.55;
    float band = 1.0 - worn.w * 0.18 * step(0.0, sin((at.y + 0.06 * noise(at * 5.0))
        * RIDGE_FREQUENCY * 0.5));
    float shine = dot(worn, SHINE);
    float tight = dot(worn, TIGHT);

    float key = max(dot(n, KEY), 0.0) * shade;
    float gloss = pow(max(dot(n, normalize(KEY - way)), 0.0), tight) * shade;
    vec3 lit = colour * crack * band * (AMBIENT * open + KEY_STRENGTH * key) + shine * gloss;
    out_color = vec4(lit, 1.0);
}
