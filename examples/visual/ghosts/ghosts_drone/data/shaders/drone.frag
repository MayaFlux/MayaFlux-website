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

const float GROUND_DIM = 0.72;
const float MOVED_LOW = 0.08;
const float MOVED_HIGH = 0.28;
const float GHOST_STRENGTH = 0.9;
const float STRIP_BOTTOM = 0.06;
const float TICK_WIDTH = 0.003;

vec3 moment(vec2 uv, uint layer)
{
    return texture(textureArray, vec3(uv, float(layer))).rgb;
}

vec3 decode_srgb(vec3 encoded)
{
    vec3 low = encoded / 12.92;
    vec3 high = pow(max((encoded + 0.055) / 1.055, vec3(0.0)), vec3(2.4));
    return mix(high, low, lessThanEqual(encoded, vec3(0.04045)));
}

vec3 hue(uint reader)
{
    if (reader == 1u) return vec3(0.93, 0.62, 0.59);
    if (reader == 2u) return vec3(0.90, 0.72, 0.36);
    if (reader == 3u) return vec3(0.82, 0.82, 0.46);
    if (reader == 4u) return vec3(0.55, 0.83, 0.74);
    if (reader == 5u) return vec3(0.47, 0.72, 0.90);
    if (reader == 6u) return vec3(0.60, 0.62, 0.93);
    if (reader == 7u) return vec3(0.77, 0.65, 0.91);
    return vec3(0.92, 0.60, 0.78);
}

float differs(vec2 uv, uint layer)
{
    float change = dot(abs(moment(uv, layer) - moment(uv, 0u)), vec3(0.3333));
    return smoothstep(MOVED_LOW, MOVED_HIGH, change);
}

void main()
{
    vec2 uv = fragTexCoord;
    vec3 colour = decode_srgb(moment(uv, 0u)) * GROUND_DIM;

    for (uint i = 1u; i < pc.layer_count; ++i) {
        float weight = pc.weights.value[i];
        if (layerData[2u * i + 1u].w < 0.5 || weight < 0.01) continue;
        vec3 ghost = decode_srgb(moment(uv, i));
        float brightness = dot(ghost, vec3(0.299, 0.587, 0.114));
        colour = mix(colour, hue(i) * (0.35 + 0.9 * brightness), differs(uv, i) * GHOST_STRENGTH * weight * weight);
    }

    if (uv.y < STRIP_BOTTOM) {
        float span = max(layerData[0].y, 1.0);
        colour = vec3(0.03);
        for (uint i = 0u; i < pc.layer_count; ++i) {
            vec4 timing = layerData[2u * i + 1u];
            if (timing.w < 0.5) continue;
            float weight = i == 0u ? 1.0 : pc.weights.value[i];
            float reach = STRIP_BOTTOM * (0.25 + 0.75 * weight);
            if (abs(uv.x - timing.z / span) < TICK_WIDTH && uv.y < reach) {
                colour = i == 0u ? vec3(0.95) : hue(i);
            }
        }
    }

    outColor = vec4(colour, 1.0);
}
