#version 460
#extension GL_EXT_buffer_reference : require

layout(location = 0) in vec2 fragTexCoord;
layout(location = 0) out vec4 outColor;

layout(set = 0, binding = 1) uniform sampler2DArray textureArray;

layout(set = 1, binding = 0) readonly buffer LayerData {
    vec4 layerData[];
};

layout(buffer_reference, std430) readonly buffer LayerWeights {
    float value[];
};

layout(push_constant) uniform PC {
    LayerWeights weights;
    uint layer_count;
    uint mode;
} pc;

const int MOMENTS = 8;
const float CRYSTAL_FADE_SECONDS = 2.5;
const int FLOW_FIRST = 0;
const int FRAME_FIRST = 8;

const float MOTION_LEAST = 0.25;
const float MOTION_FULL = 1.5;
const float ENERGY_GAIN = 0.3;

const float COARSE_CELLS_ACROSS = 6.0;
const float FINE_CELLS_ACROSS = 16.0;
const float FINEST_CELLS_ACROSS = 42.0;
const float FINE_ENERGY = 0.3;
const float FINEST_ENERGY = 0.65;

const float SEED_JITTER = 0.85;
const float AREA_SPREAD_CELLS = 0.35;
const float PERSON_LEAST = 0.3;
const float PERSON_FULL = 0.7;
const float PLANE_GAIN = 0.45;
const float SHADE_LEAST = 0.6;
const float SHADE_MOST = 1.4;
const float CRACK_PIXELS = 1.3;
const float CRACK_AMOUNT = 0.7;
const vec3 CRACK_COLOUR = vec3(0.02, 0.018, 0.015);

const vec3 LUMA = vec3(0.2126, 0.7152, 0.0722);

struct Nearest {
    float first;
    float second;
    vec2 seed;
    float cell_pixels;
};

vec2 hash22(vec2 p)
{
    p = vec2(dot(p, vec2(127.1, 311.7)), dot(p, vec2(269.5, 183.3)));
    return fract(sin(p) * 43758.5453);
}

/** @brief The linear value of an sRGB encoded colour, which the window encodes again as it shows it. */
vec3 decoded(vec3 encoded)
{
    return mix(encoded / 12.92, pow((encoded + 0.055) / 1.055, vec3(2.4)), step(vec3(0.04045), encoded));
}

/**
 * @brief How much has moved at a place and round it over the last few moments, from none to one.
 *
 * Each moment counts the length of the flow there, between a least and a full motion in pixels, so smooth
 * skin counts as well as an edge. The densest of three places is taken, so a motion that passes through an
 * area counts for the whole area.
 */
float energy_at(vec2 unit, vec2 spread, int moments)
{
    float peak = 0.0;
    for (int tap = 0; tap < 3; ++tap) {
        const vec2 at = unit + (tap == 1 ? vec2(spread.x, 0.0) : (tap == 2 ? vec2(0.0, spread.y) : vec2(0.0)));
        float sum = 0.0;
        for (int moment = 0; moment < moments; ++moment) {
            const vec2 flow = texture(textureArray, vec3(clamp(at, vec2(0.0), vec2(1.0)), float(FLOW_FIRST + moment))).xy;
            sum += smoothstep(MOTION_LEAST, MOTION_FULL, length(flow));
        }
        peak = max(peak, sum);
    }
    return 1.0 - exp(-peak * ENERGY_GAIN * float(MOMENTS) / float(moments));
}

/** @brief Offer the seeds of one grid, a finer grid only where enough has moved round the seed. */
void offer_seeds(inout Nearest found, vec2 pixel, vec2 view_pixels, float cells_across, float least_energy, int gating)
{
    const float cell_pixels = view_pixels.x / cells_across;
    const vec2 base = floor(pixel / cell_pixels);
    const vec2 spread = vec2(AREA_SPREAD_CELLS * cell_pixels) / view_pixels;

    for (int y = -1; y <= 1; ++y) {
        for (int x = -1; x <= 1; ++x) {
            const vec2 cell = base + vec2(float(x), float(y));
            const vec2 seed = (cell + 0.5 + (hash22(cell) - 0.5) * SEED_JITTER) * cell_pixels;

            if (least_energy > 0.0 && energy_at(clamp(seed / view_pixels, vec2(0.0), vec2(1.0)), spread, gating) < least_energy) {
                continue;
            }

            const float distance_to_seed = distance(pixel, seed);
            if (distance_to_seed < found.first) {
                found.second = found.first;
                found.first = distance_to_seed;
                found.seed = seed;
                found.cell_pixels = cell_pixels;
            } else if (distance_to_seed < found.second) {
                found.second = distance_to_seed;
            }
        }
    }
}

/** @brief The person's colour at a place and moment, and in alpha how much of the place was the person. */
vec4 frame_colour(vec2 unit, int moment)
{
    const vec4 seen = texture(textureArray, vec3(clamp(unit, vec2(0.0), vec2(1.0)), float(FRAME_FIRST + moment)));
    return vec4(decoded(seen.rgb), seen.a);
}

/**
 * @brief The person alone, held still and cut into facets.
 *
 * layerData[0] is the time since the key, how many moments are held and the time since the swarm began, negative before it
 * does. With no moments held the person is shown as cut out. Held, the facets form from the moments held
 * so far: fine where there was motion, each showing one held moment.
 */
void main()
{
    const vec4 cue = layerData[0];
    const int held = clamp(int(cue.y + 0.5), 1, MOMENTS);
    const float swarm_mix = smoothstep(0.0, CRYSTAL_FADE_SECONDS, cue.z);

    if (swarm_mix >= 0.999) {
        outColor = vec4(0.0, 0.0, 0.0, 1.0);
        return;
    }

    if (cue.y < 0.5) {
        const vec4 live = frame_colour(fragTexCoord, 0);
        outColor = vec4(live.rgb / max(live.a, 0.05) * smoothstep(PERSON_LEAST, PERSON_FULL, live.a) * pc.weights.value[0], 1.0);
        return;
    }

    const vec2 view_pixels = vec2(1.0) / vec2(abs(dFdx(fragTexCoord.x)), abs(dFdy(fragTexCoord.y)));
    const vec2 pixel = fragTexCoord * view_pixels;
    const int gating = min(3, held);

    Nearest found = Nearest(1.0e9, 1.0e9, vec2(0.0), view_pixels.x / COARSE_CELLS_ACROSS);
    offer_seeds(found, pixel, view_pixels, COARSE_CELLS_ACROSS, 0.0, gating);
    offer_seeds(found, pixel, view_pixels, FINE_CELLS_ACROSS, FINE_ENERGY, gating);
    offer_seeds(found, pixel, view_pixels, FINEST_CELLS_ACROSS, FINEST_ENERGY, gating);

    const vec2 seed_unit = clamp(found.seed / view_pixels, vec2(0.0), vec2(1.0));
    const vec2 spread = vec2(AREA_SPREAD_CELLS * found.cell_pixels) / view_pixels;

    const float energy = energy_at(seed_unit, spread, held);
    const int moment = clamp(int(floor(hash22(found.seed).x * energy * float(held))), 0, held - 1);

    const vec4 left = frame_colour(seed_unit - vec2(spread.x, 0.0), moment);
    const vec4 right = frame_colour(seed_unit + vec2(spread.x, 0.0), moment);
    const vec4 above = frame_colour(seed_unit - vec2(0.0, spread.y), moment);
    const vec4 below = frame_colour(seed_unit + vec2(0.0, spread.y), moment);
    const vec4 middle = frame_colour(seed_unit, moment);

    const vec4 averaged = (2.0 * middle + left + right + above + below) / 6.0;
    const float person = smoothstep(PERSON_LEAST, PERSON_FULL, averaged.a);
    const vec3 flat_colour = averaged.rgb / max(averaged.a, 0.05);
    const vec2 slope = vec2(dot(right.rgb - left.rgb, LUMA), dot(below.rgb - above.rgb, LUMA));
    const vec2 across_facet = (pixel - found.seed) / (0.5 * found.cell_pixels);
    const float shade = clamp(1.0 + PLANE_GAIN * dot(slope, across_facet) / max(dot(flat_colour, LUMA), 0.05), SHADE_LEAST, SHADE_MOST);

    vec3 colour = flat_colour * shade;
    const float crack = 1.0 - smoothstep(0.0, CRACK_PIXELS, found.second - found.first);
    colour = mix(colour, CRACK_COLOUR, crack * CRACK_AMOUNT);

    outColor = vec4(colour * person * (1.0 - swarm_mix) * pc.weights.value[0], 1.0);
}
