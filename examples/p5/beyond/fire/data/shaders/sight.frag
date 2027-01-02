#version 460
#extension GL_GOOGLE_include_directive : enable

// You look through the air, step by step: flames shine, smoke dims, and what stands there is lit by both.

layout(set = 1, binding = 0, std430) readonly buffer Told { vec4 told[]; };
layout(set = 1, binding = 1, std430) readonly buffer Burning { vec4 burning[]; };
layout(location = 0) in vec2 looks;
layout(location = 0) out vec4 shown;
layout(set = 1, binding = 2, std430) readonly buffer Ground { float ground[]; };
#include "include/air.glsl"
#include "include/ground.glsl"

const vec3 HIGHEST = vec3(1.0, 3.0, 1.0);

vec4 air(vec3 p)
{
    vec3 q = (p - LOWEST) / CELL - 0.5;
    ivec3 c = ivec3(floor(q));
    vec3 f = q - vec3(c);
    vec4 a = mix(burning[at(c)], burning[at(c + ivec3(1, 0, 0))], f.x);
    vec4 b = mix(burning[at(c + ivec3(0, 1, 0))], burning[at(c + ivec3(1, 1, 0))], f.x);
    vec4 d = mix(burning[at(c + ivec3(0, 0, 1))], burning[at(c + ivec3(1, 0, 1))], f.x);
    vec4 e = mix(burning[at(c + ivec3(0, 1, 1))], burning[at(c + ivec3(1, 1, 1))], f.x);
    return mix(mix(a, b, f.y), mix(d, e, f.y), f.z);
}

float fine(vec3 p) { return 0.55 * rough(p) + 0.30 * rough(p * 2.1 + 5.0) + 0.15 * rough(p * 4.3 + 9.0); }

/** The colour of something as hot as this. */
vec3 hot(float t)
{
    return vec3(1.0, 0.22, 0.030) * smoothstep(0.0, 0.45, t) + vec3(0.7, 0.50, 0.12) * smoothstep(0.50, 1.35, t)
        + vec3(0.5, 0.75, 0.75) * smoothstep(1.4, 2.3, t);
}

vec3 solid(vec3 p, vec3 ray)
{
    float e = CELL;
    vec3 normal = -normalize(vec3(air(p + vec3(e, 0, 0)).z - air(p - vec3(e, 0, 0)).z,
        air(p + vec3(0, e, 0)).z - air(p - vec3(0, e, 0)).z, air(p + vec3(0, 0, e)).z - air(p - vec3(0, 0, e)).z) + 1e-5);
    vec3 bump = vec3(fine(p * 60.0), fine(p * 60.0 + 20.0), fine(p * 60.0 + 40.0)) - 0.5;
    normal = normalize(normal + 0.9 * bump);
    vec4 out_ = air(p + normal * 2.5 * e);
    vec3 towards = vec3(air(p + normal * 2.0 * e + vec3(3.0 * e, 0, 0)).w - air(p + normal * 2.0 * e - vec3(3.0 * e, 0, 0)).w,
        air(p + normal * 2.0 * e + vec3(0, 3.0 * e, 0)).w - air(p + normal * 2.0 * e - vec3(0, 3.0 * e, 0)).w,
        air(p + normal * 2.0 * e + vec3(0, 0, 3.0 * e)).w - air(p + normal * 2.0 * e - vec3(0, 0, 3.0 * e)).w);
    float facing = 0.35 + 0.65 * max(dot(normal, normalize(towards + 1e-4)), 0.0);
    vec3 wood = mix(vec3(0.050, 0.038, 0.032), vec3(0.17, 0.10, 0.06), fine(p * vec3(40.0, 15.0, 40.0)));
    vec3 colour = wood * vec3(1.0, 0.50, 0.20) * out_.w * 2.2 * facing;
    colour += wood * vec3(0.25, 0.35, 0.50) * 0.10 * (0.5 + 0.5 * normal.y);
    colour += vec3(1.0, 0.6, 0.3) * out_.w * 0.10 * pow(max(dot(reflect(ray, normal), normalize(towards + 1e-4)), 0.0), 12.0);

    // Embers sit in the cracks.
    float cracks = 1.0 - abs(2.0 * fine(p * 26.0) - 1.0);
    float glows = smoothstep(0.15, 0.9, max(air(p).x, out_.x)) * smoothstep(0.74, 0.97, cracks);
    return colour + hot(0.35 + 0.6 * glows) * glows * 0.70;
}

float of_ground(vec2 p, int what)
{
    vec2 q = (p / REACH * 0.5 + 0.5) * float(SIDE) - 0.5;
    ivec2 c = ivec2(floor(q));
    vec2 f = q - vec2(c);
    float sum = 0.0;
    for (int n = 0; n < 4; ++n) {
        ivec2 k = clamp(c + ivec2(n & 1, n >> 1), ivec2(0), ivec2(SIDE - 1));
        vec2 w = mix(1.0 - f, f, vec2(n & 1, n >> 1));
        sum += ground[(k.y * SIDE + k.x) * 18 + what] * w.x * w.y;
    }
    return sum * step(max(abs(p.x), abs(p.y)), REACH);
}

/** One grain of the ground: how high it stands, and which one it is. */
vec2 grain(vec2 p)
{
    ivec2 c = ivec2(floor(p));
    vec2 best = vec2(9.0, 0.0);
    for (int n = 0; n < 9; ++n) {
        ivec2 k = c + ivec2(n % 3 - 1, n / 3 - 1);
        uint w = uint(k.x + 9000) * 7919u + uint(k.y + 9000) * 104729u;
        float d = distance(p, vec2(k) + 0.2 + 0.6 * vec2(chance(w), chance(w + 1u)));
        if (d < best.x)
            best = vec2(d, chance(w + 2u));
    }
    return best;
}

/** The ground, grain by grain. Ash lies on it in drifts, soft and pale, and some of it is still warm. */
vec3 floor_at(vec3 p, float light, float away)
{
    float ash = of_ground(p.xz, 1);
    float drift = smoothstep(0.12, 1.15, ash + 0.5 * (fine(vec3(p.xz * 9.0, 4.0)) - 0.5));
    float e = 0.012;
    vec2 slope = vec2(of_ground(p.xz + vec2(e, 0.0), 1) - of_ground(p.xz - vec2(e, 0.0), 1),
        of_ground(p.xz + vec2(0.0, e), 1) - of_ground(p.xz - vec2(0.0, e), 1));
    const float FINE = 620.0;
    vec2 g = grain(p.xz * FINE);
    vec2 gx = grain(p.xz * FINE + vec2(0.25, 0.0)), gz = grain(p.xz * FINE + vec2(0.0, 0.25));
    float near = 1.0 - smoothstep(0.35, 1.5, away);
    vec3 normal = normalize(vec3((gx.x - g.x) * 2.2 * near * (1.0 - 0.6 * drift) - 0.30 * slope.x, 1.0,
        (gz.x - g.x) * 2.2 * near * (1.0 - 0.6 * drift) - 0.30 * slope.y));
    vec3 to = normalize(vec3(0.0, 0.45, 0.0) - p);
    float lit = 0.25 + 0.95 * max(dot(normal, to), 0.0);
    vec3 earth = mix(vec3(0.060, 0.042, 0.034), vec3(0.150, 0.110, 0.085), g.y) * mix(1.0, 0.55, smoothstep(0.35, 0.75, g.x) * near);
    vec3 pale = mix(vec3(0.25, 0.235, 0.23), vec3(0.44, 0.42, 0.41), 0.5 * g.y + 0.5 * fine(vec3(p.xz * 60.0, 1.0)));
    vec3 skin = mix(earth, pale, drift);
    vec3 colour = skin * vec3(1.0, 0.52, 0.24) * light * 3.4 * lit;
    colour += skin * vec3(0.55, 0.75, 1.0) * 0.045 * (0.5 + 0.5 * normal.y) * exp(-dot(p.xz, p.xz) * 0.35);
    // The morning comes in low. Every drift of ash has a light side and a long shadow, and so has every shoot.
    float morning = smoothstep(0.0, 1.0, ground[(SIDE / 2 * SIDE + SIDE / 2) * 18 + 3]);
    if (morning > 0.0) {
        vec3 low = normalize(MORNING);
        float open_ = 1.0;
        for (int n = 1; n <= 22; ++n) {
            vec3 q = p + low * 0.0115 * float(n);
            ivec2 k = cell_of(q.xz);
            uint i = uint(k.y * SIDE + k.x);
            open_ *= 1.0 - 0.72 * step(q.y, ground[i * 18u] * shoot(i) * 1.5);
            open_ *= 1.0 - 0.10 * smoothstep(0.0, 0.10, of_ground(q.xz, 1) * 0.045 - ash * 0.045 - q.y);
        }
        vec3 drifts = normalize(vec3(-slope.x * 2.2 + (gx.x - g.x) * 0.55 * near, 1.0, -slope.y * 2.2 + (gz.x - g.x) * 0.55 * near));
        float side = max(dot(drifts, low), 0.0);
        float there = exp(-dot(p.xz, p.xz) * 0.16);
        colour += skin * vec3(1.0, 0.77, 0.56) * side * open_ * morning * 0.80 * there * (0.25 + 0.75 * drift);
        colour += skin * vec3(0.42, 0.58, 0.90) * 0.022 * morning * there;
    }
    float warm = of_ground(p.xz, 2);
    float ember = smoothstep(0.12, 0.7, warm) * step(0.965, g.y) * (0.6 + 0.4 * sin(told[0].x * 2.0 + g.y * 900.0));
    colour += vec3(1.0, 0.22, 0.03) * ember * 2.2 * near * (1.0 - smoothstep(0.10, 0.50, g.x));
    return colour;
}

void main()
{
    vec3 eye = told[2].xyz;
    vec3 ahead = normalize(cross(told[4].xyz, told[3].xyz));
    vec3 ray = normalize(ahead + looks.x * told[3].xyz + looks.y * told[4].xyz);
    float t = told[0].x;

    vec3 colour = mix(vec3(0.0035, 0.0045, 0.0065), vec3(0.0015, 0.0018, 0.0028), smoothstep(-0.1, 0.5, ray.y));
    float morning = smoothstep(0.0, 1.0, ground[(SIDE / 2 * SIDE + SIDE / 2) * 18 + 3]);
    float low = pow(max(dot(normalize(vec3(ray.x, 0.0, ray.z)), normalize(vec3(MORNING.x, 0.0, MORNING.z))), 0.0), 2.0);
    colour += morning * exp(-max(ray.y, 0.0) * 9.0) * mix(vec3(0.0020, 0.0032, 0.0060), vec3(0.030, 0.017, 0.011), low);
    float end = 1e9;
    if (ray.y < 0.0) {
        end = -eye.y / ray.y;
        vec3 p = eye + ray * end;
        vec3 in_ = clamp(p, LOWEST + 0.03, HIGHEST - 0.03);
        float far = length(p - in_);
        float light = air(vec3(in_.x, 0.05, in_.z)).w / (1.0 + 9.0 * far * far) ;
        colour += floor_at(p, light, length(p - eye));
    }

    vec3 a = (LOWEST - eye) / ray;
    vec3 b = (HIGHEST - eye) / ray;
    vec3 lo = min(a, b), hi = max(a, b);
    float from = max(max(lo.x, max(lo.y, lo.z)), 0.0);
    float to = min(min(hi.x, min(hi.y, hi.z)), end);
    vec3 sum = vec3(0.0);
    float through = 1.0;
    if (from < to) {
        const float STEP = 0.011;
        float s = from + STEP * fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715))));
        for (int n = 0; n < 330 && s < to && through > 0.01; ++n, s += STEP) {
            vec3 p = eye + ray * s;
            vec4 is = air(p);
            is.xy *= 1.0 - smoothstep(0.72, 0.98, max(abs(p.x), abs(p.z)));
            if (is.z > 0.42) {
                // Go back to where its skin is.
                float near = s - STEP, far = s;
                for (int k = 0; k < 6; ++k) {
                    float half_ = 0.5 * (near + far);
                    if (air(eye + ray * half_).z > 0.42)
                        far = half_;
                    else
                        near = half_;
                }
                p = eye + ray * far;
                sum += through * solid(p, ray);
                through = 0.0;
                break;
            }
            if (is.x + is.y < 0.01)
                continue;
            // Finer than the grid: the flames are torn by a noise that rises with them.
            // Where the air turns, they are wound round each other.
            float a = told[5].w * (1.5 * p.y - 0.9 * t);
            vec3 wound = vec3(cos(a) * p.x - sin(a) * p.z, p.y, sin(a) * p.x + cos(a) * p.z);
            vec3 q = wound * vec3(11.0, 11.0 - 1.6 * abs(told[5].w), 11.0) - vec3(0.0, t * 15.0, 0.0);
            float torn = fine(q + 1.6 * fine(q * 0.5));
            float heat = is.x * (0.45 + 1.15 * torn) - 0.16 * (1.0 - torn);
            float shines = smoothstep(0.10, 0.75, heat);
            float smoke = is.y * smoothstep(0.15, 0.75, torn + 0.25 * is.y) * (1.0 - 0.85 * shines);
            vec3 gives = hot(heat) * shines * shines * 2.3;
            vec3 lit = smoke * (vec3(1.0, 0.42, 0.16) * is.w * 0.75 + vec3(0.050, 0.066, 0.092) * (0.45 + 0.55 * smoothstep(0.3, 2.6, p.y))) * 5.0;
            sum += through * (gives + lit) * STEP;
            through *= exp(-(smoke * 6.5 + shines * 3.4) * STEP);
        }
    }
    colour = sum + through * colour;
    colour *= 1.15;
    colour = (colour * (2.51 * colour + 0.03)) / (colour * (2.43 * colour + 0.59) + 0.14);
    shown = vec4(clamp(colour, 0.0, 1.0), 1.0);
}
