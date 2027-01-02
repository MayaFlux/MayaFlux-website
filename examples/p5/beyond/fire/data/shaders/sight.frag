#version 460
#extension GL_GOOGLE_include_directive : enable

// You look through the air, step by step: flames shine, smoke dims, and what stands there is lit by both.

layout(set = 1, binding = 0, std430) readonly buffer Told { vec4 told[]; };
layout(set = 1, binding = 1, std430) readonly buffer Burning { vec4 burning[]; };
layout(location = 0) in vec2 looks;
layout(location = 0) out vec4 shown;
#include "include/air.glsl"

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

void main()
{
    vec3 eye = told[2].xyz;
    vec3 ahead = normalize(cross(told[4].xyz, told[3].xyz));
    vec3 ray = normalize(ahead + looks.x * told[3].xyz + looks.y * told[4].xyz);
    float t = told[0].x;

    vec3 colour = mix(vec3(0.0035, 0.0045, 0.0065), vec3(0.0015, 0.0018, 0.0028), smoothstep(-0.1, 0.5, ray.y));
    float end = 1e9;
    if (ray.y < 0.0) {
        end = -eye.y / ray.y;
        vec3 p = eye + ray * end;
        vec3 in_ = clamp(p, LOWEST + 0.03, HIGHEST - 0.03);
        float far = length(p - in_);
        float light = air(vec3(in_.x, 0.05, in_.z)).w / (1.0 + 9.0 * far * far) ;
        float dust = 0.5 + 0.8 * fine(p * 22.0) * fine(p * 3.0);
        colour += vec3(0.16, 0.085, 0.045) * dust * light * 2.6;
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
