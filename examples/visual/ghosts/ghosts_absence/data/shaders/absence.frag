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

vec3 moment(vec2 uv, uint layer)
{
    return texture(textureArray, vec3(uv, float(layer))).rgb;
}

float light(vec3 c)
{
    return dot(c, vec3(0.299, 0.587, 0.114));
}

float hash(vec2 p)
{
    p = fract(p * vec2(123.34, 456.21));
    p += dot(p, p + 45.32);
    return fract(p.x * p.y);
}

vec3 decode_srgb(vec3 encoded)
{
    vec3 low = encoded / 12.92;
    vec3 high = pow(max((encoded + 0.055) / 1.055, vec3(0.0)), vec3(2.4));
    return mix(high, low, lessThanEqual(encoded, vec3(0.04045)));
}

void main()
{
    vec2 uv = fragTexCoord;
    float clock = layerData[0].x;

    vec3 now = moment(uv, 0u);
    vec2 centre = uv - 0.5;
    vec3 room = vec3(light(now)) * vec3(1.0, 0.82, 0.74) * 0.55;
    room *= 1.0 - 1.6 * dot(centre, centre);

    vec3 apparition = vec3(0.0);
    for (uint i = 10u; i < pc.layer_count; i += 3u) {
        vec3 old = moment(uv, i);
        float there = smoothstep(0.10, 0.36, dot(abs(old - now), vec3(0.3333)));
        float flicker = step(0.42, hash(vec2(float(i), floor(clock * 7.0))));
        float breath = 0.5 + 0.5 * sin(clock * 0.6 + float(i));
        float negative = 1.0 - light(old);
        apparition = max(apparition, vec3(1.0, 0.10, 0.06) * negative * there * flicker * breath);
    }

    outColor = vec4(decode_srgb(clamp(room + apparition, 0.0, 1.0)), 1.0);
}
