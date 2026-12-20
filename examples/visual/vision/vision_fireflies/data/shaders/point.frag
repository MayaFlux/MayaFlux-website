#version 460

layout(location = 0) in vec4 in_color;
layout(location = 1) in vec2 in_uv;
layout(location = 2) in vec3 in_normal;
layout(location = 3) in vec4 in_tangent;
layout(location = 4) flat in uint in_held;

layout(location = 0) out vec4 out_colour;

layout(set = 0, binding = 2) uniform sampler2DArray held_layers;

const int MOMENTS = 8;
const int FLOW_FIRST = 0;
const int FRAME_FIRST = 8;
const float MOTION_LEAST = 0.25;
const float MOTION_FULL = 1.5;
const float ENERGY_GAIN = 0.3;
const float AREA_SPREAD_CELLS = 0.35;
const float PERSON_LEAST = 0.3;
const float PERSON_FULL = 0.7;
const float CELLS_ACROSS = 112.0;
const vec2 VIEW_PIXELS = vec2(1280.0, 720.0);

const float PI = 3.14159265359;
const float TAU = 6.28318530718;
const float SHAPE_RADIUS = 0.86;
const float SHAPE_IRREGULAR = 0.2;
const float CRACK_START = 0.8;
const float CRACK_AMOUNT = 0.8;
const vec3 CRACK_COLOUR = vec3(0.02, 0.018, 0.015);
const float PLANE_GAIN = 0.45;
const float SHADE_LEAST = 0.6;
const float SHADE_MOST = 1.4;
const vec3 LUMA = vec3(0.2126, 0.7152, 0.0722);
const vec3 LIGHT = vec3(-0.35, 0.55, 0.75);
const float AMBIENT = 0.5;
const float DIFFUSE = 0.6;
const float GLINT_SHARPNESS = 26.0;
const float GLINT_AMOUNT = 0.5;
const float FLASH_SHARPNESS = 7.0;
const float HUE_PHASE = 0.6;
const vec3 WARM_PALETTE = vec3(0.85, 1.0, 0.35);
const vec3 COOL_PALETTE = vec3(0.35, 0.85, 1.0);
const float PALETTE_AMOUNT = 0.85;
const float GLOW_FALLOFF = 5.0;
const float EMBER = 0.14;
const float FLASH_GAIN = 2.6;
const vec3 FIREFLY_WARMTH = vec3(1.0, 0.93, 0.55);
const float WARMTH = 0.4;

vec2 hash22(vec2 p)
{
    p = vec2(dot(p, vec2(127.1, 311.7)), dot(p, vec2(269.5, 183.3)));
    return fract(sin(p) * 43758.5453);
}

float hash11(float n)
{
    return fract(sin(n * 12.9898 + 4.1414) * 43758.5453);
}

float hue_of(vec3 rgb)
{
    const float top = max(rgb.r, max(rgb.g, rgb.b));
    const float span = max(top - min(rgb.r, min(rgb.g, rgb.b)), 1.0e-5);
    float hue = 0.0;
    if (top == rgb.r) {
        hue = mod((rgb.g - rgb.b) / span, 6.0);
    } else if (top == rgb.g) {
        hue = (rgb.b - rgb.r) / span + 2.0;
    } else {
        hue = (rgb.r - rgb.g) / span + 4.0;
    }
    return hue / 6.0;
}

vec3 decoded(vec3 encoded)
{
    return mix(encoded / 12.92, pow((encoded + 0.055) / 1.055, vec3(2.4)), step(vec3(0.04045), encoded));
}

float energy_at(vec2 unit, vec2 spread, int moments)
{
    float peak = 0.0;
    for (int tap = 0; tap < 3; ++tap) {
        const vec2 at = unit + (tap == 1 ? vec2(spread.x, 0.0) : (tap == 2 ? vec2(0.0, spread.y) : vec2(0.0)));
        float sum = 0.0;
        for (int moment = 0; moment < moments; ++moment) {
            const vec2 flow = texture(held_layers, vec3(clamp(at, vec2(0.0), vec2(1.0)), float(FLOW_FIRST + moment))).xy;
            sum += smoothstep(MOTION_LEAST, MOTION_FULL, length(flow));
        }
        peak = max(peak, sum);
    }
    return 1.0 - exp(-peak * ENERGY_GAIN * float(MOMENTS) / float(moments));
}

vec4 held_at(vec2 uv, float layer)
{
    return texture(held_layers, vec3(clamp(uv, vec2(0.0), vec2(1.0)), layer));
}

/** @brief The radius of an irregular polygon with a few straight sides along an angle: each rest facet is its own shard. */
float shard_radius(float angle, float seed)
{
    const float sides = 5.0 + floor(seed * 4.0);
    const float sector = TAU / sides;
    const float whole = floor(angle / sector);
    const float inside = angle - whole * sector;
    const float regular = cos(PI / sides) / cos(inside - PI / sides);
    const float irregular = 1.0 - SHAPE_IRREGULAR * hash11(seed * 91.0 + whole);
    return regular * irregular * SHAPE_RADIUS;
}

/**
 * @brief A facet of the held crystal that is a shard while it sits in the crystal and a firefly once it lets go.
 *
 * It exists only where the person was at its home. A shard is shaded as in the crystal. A firefly is a soft light in the
 * colour of the place it came from, a dim ember between flashes and a bright flash that is added to whatever is behind it.
 * Its flash is offset by the hue of that place, so places of one hue flash together, and brighter places flash stronger.
 */
void main()
{
    const float excite = in_color.x;
    const float free_amount = in_color.y;
    const float swarm_mix = in_color.w;
    const float dither = fract(sin(dot(gl_FragCoord.xy, vec2(12.9898, 78.233))) * 43758.5453);
    if (dither > swarm_mix) {
        discard;
    }

    const vec2 p = (gl_PointCoord - 0.5) * 2.0;
    const float radius = length(p);
    const float seed = in_tangent.x;

    const vec2 home = in_uv;
    const int moments = clamp(int(in_held), 1, MOMENTS);
    const vec2 spread = vec2(AREA_SPREAD_CELLS * VIEW_PIXELS.x / CELLS_ACROSS) / VIEW_PIXELS;

    const float energy = energy_at(home, spread, moments);
    const int moment = clamp(int(floor(hash22(home * VIEW_PIXELS).x * energy * float(moments))), 0, moments - 1);
    const float layer = float(FRAME_FIRST + moment);
    const vec4 middle = held_at(home, layer);
    if (smoothstep(PERSON_LEAST, PERSON_FULL, middle.a) < 0.5) {
        discard;
    }
    const vec3 flat_colour = decoded(middle.rgb) / max(middle.a, 0.05);

    if (free_amount < 0.5) {
        const float angle = mod(atan(p.y, p.x) + TAU, TAU);
        const float edge = radius / shard_radius(angle, seed);
        if (edge > 1.0) {
            discard;
        }
        vec3 colour = mix(flat_colour, CRACK_COLOUR, smoothstep(CRACK_START, 1.0, edge) * CRACK_AMOUNT);
        out_colour = vec4(colour, 1.0);
        return;
    }

    if (radius > 1.0) {
        discard;
    }
    const float flash = pow(0.5 + 0.5 * sin(in_normal.y + HUE_PHASE * TAU * hue_of(flat_colour)), FLASH_SHARPNESS);
    const float glow = max(flash, excite);
    const float brightness = 0.55 + 1.1 * dot(flat_colour, LUMA);
    const int palette = int(in_normal.z + 0.5);
    vec3 tint = mix(flat_colour, FIREFLY_WARMTH, WARMTH);
    if (palette == 1) {
        tint = mix(flat_colour, WARM_PALETTE, PALETTE_AMOUNT);
    } else if (palette == 2) {
        tint = mix(flat_colour, COOL_PALETTE, PALETTE_AMOUNT);
    }
    const float falloff = exp(-radius * radius * GLOW_FALLOFF);
    const vec3 light = tint * (EMBER + FLASH_GAIN * glow * brightness) * falloff;
    out_colour = vec4(light * free_amount, 0.0);
}
