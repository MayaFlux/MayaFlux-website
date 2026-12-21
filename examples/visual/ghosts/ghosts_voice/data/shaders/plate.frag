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

const vec3 GREY = vec3(0.299, 0.587, 0.114);
const float ZOOM = 1.5;
const vec2 CENTRE = vec2(0.5, 0.6);
const float PLATE_LOW = 0.06;
const float PLATE_HIGH = 0.72;
const float EDGE = 0.02;
const float SEAM = 0.05;
const float STRIP_BOTTOM = 0.06;
const float TICK_WIDTH = 0.004;

vec3 decode_srgb(vec3 encoded)
{
    vec3 low = encoded / 12.92;
    vec3 high = pow(max((encoded + 0.055) / 1.055, vec3(0.0)), vec3(2.4));
    return mix(high, low, lessThanEqual(encoded, vec3(0.04045)));
}

vec3 film_colour(uint film, vec2 uv)
{
    return decode_srgb(texture(textureArray, vec3(uv, float(film))).rgb);
}

float plate_height(vec2 uv)
{
    vec2 texel = 1.0 / vec2(textureSize(textureArray, 0).xy);
    float sum = 0.0;
    for (int i = -1; i <= 1; ++i) {
        for (int j = -1; j <= 1; ++j) {
            sum += dot(texture(textureArray, vec3(uv + vec2(i, j) * texel, 2.0)).rgb, GREY);
        }
    }
    return smoothstep(PLATE_LOW, PLATE_HIGH, sum / 9.0);
}

void main()
{
    vec2 uv = fragTexCoord;
    float dancers = pc.weights.value[0];
    float ring = pc.weights.value[1];
    float height = plate_height(uv);
    float reach = 1.0 - dancers;

    vec3 world = film_colour(1u, uv) * mix(0.55, 1.0, ring);

    vec2 near = (uv - 0.5) / ZOOM + CENTRE;
    vec3 shot = texture(textureArray, vec3(near, 0.0)).rgb;
    float figure = 1.0 - smoothstep(0.02, 0.10, shot.g - max(shot.r, shot.b));
    float window = smoothstep(reach - EDGE, reach + EDGE, height) * smoothstep(0.0, 0.05, dancers);
    vec3 colour = mix(world, decode_srgb(shot), figure * window);

    float outline = (1.0 - smoothstep(0.0, SEAM, abs(height - reach))) * smoothstep(0.0, 0.05, dancers);
    colour = mix(colour, film_colour(2u, uv) * 1.4, 0.9 * outline);

    if (uv.y < STRIP_BOTTOM) {
        colour = vec3(0.03);
        for (uint film = 0u; film < 2u; ++film) {
            float span = max(layerData[2u * film].x, 1.0);
            float tall = STRIP_BOTTOM * (0.25 + 0.75 * pc.weights.value[film]);
            if (abs(uv.x - layerData[2u * film + 1u].z / span) < TICK_WIDTH && uv.y < tall) {
                colour = film == 0u ? vec3(0.93, 0.62, 0.59) : vec3(0.47, 0.72, 0.90);
            }
        }
    }

    outColor = vec4(colour, 1.0);
}
