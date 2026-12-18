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

vec3 enamel(uint layer)
{
    float pick = hash(vec2(float(layer), 7.0));
    if (pick < 0.42) return vec3(0.04, 0.04, 0.05);
    if (pick < 0.62) return vec3(0.95, 0.93, 0.88);
    if (pick < 0.78) return vec3(0.76, 0.55, 0.20);
    if (pick < 0.90) return vec3(0.60, 0.63, 0.66);
    if (pick < 0.97) return vec3(0.30, 0.16, 0.08);
    return vec3(0.82, 0.22, 0.10);
}

float moved(vec2 uv, uint older, uint newer)
{
    float change = dot(abs(moment(uv, older) - moment(uv, newer)), vec3(0.3333));
    return smoothstep(0.10, 0.30, change);
}

void main()
{
    vec2 uv = fragTexCoord;
    vec2 texel = 1.0 / vec2(textureSize(textureArray, 0).xy);

    vec3 canvas = vec3(0.80, 0.74, 0.62) * (0.93 + 0.07 * hash(uv * vec2(900.0, 500.0)));

    for (uint i = pc.layer_count - 1u; i >= 3u; i -= 3u) {
        float here = moved(uv, i, i - 3u);
        float across = moved(uv + vec2(texel.x * 4.0, 0.0), i, i - 3u);
        float down = moved(uv + vec2(0.0, texel.y * 4.0), i, i - 3u);
        float line = clamp(abs(here - across) + abs(here - down), 0.0, 1.0);
        float drip = moved(uv - vec2(0.0, texel.y * 12.0), i, i - 3u) * (1.0 - here);
        float spatter = drip * smoothstep(0.55, 0.95, hash(vec2(uv.x * 500.0, float(i))));
        float paint = smoothstep(0.35, 0.8, line) + spatter;
        canvas = mix(canvas, enamel(i), clamp(paint, 0.0, 1.0));
    }

    outColor = vec4(decode_srgb(canvas), 1.0);
}
