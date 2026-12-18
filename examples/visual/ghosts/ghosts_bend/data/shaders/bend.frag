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


vec2 twirl(vec2 uv, float angle)
{
    vec2 p = uv - 0.5;
    float falloff = 1.0 - smoothstep(0.0, 0.85, length(p));
    float a = angle * falloff;
    float c = cos(a);
    float s = sin(a);
    return vec2(c * p.x - s * p.y, s * p.x + c * p.y) + 0.5;
}

vec2 flow(vec2 uv, vec2 texel, uint newer, uint older)
{
    float here = light(moment(uv, newer));
    vec2 g = vec2(
        light(moment(uv + vec2(texel.x, 0.0), newer)) - here,
        light(moment(uv + vec2(0.0, texel.y), newer)) - here);
    float change = light(moment(uv, older)) - here;
    vec2 v = -change * g / (dot(g, g) + 0.002);
    return clamp(v, vec2(-22.0), vec2(22.0)) * texel;
}

void main()
{
    vec2 uv = fragTexCoord;
    vec2 texel = 1.0 / vec2(textureSize(textureArray, 0).xy);
    float clock = layerData[0].x;

    float lean = (light(moment(uv, 9u)) - 0.5) * 3.2 + 1.1 * sin(clock * 0.31);
    vec2 turned = twirl(uv, lean);

    vec2 toward = flow(turned, texel, 3u, 13u) * 5.0;
    float between = 0.5 + 0.5 * sin(clock * 0.4 + 6.0 * light(moment(uv, 21u)));

    vec3 forward = vec3(
        moment(turned + toward, 3u).r,
        moment(turned + toward * 0.75, 3u).g,
        moment(turned + toward * 0.5, 3u).b);
    vec3 backward = vec3(
        moment(turned - toward * 0.5, 13u).r,
        moment(turned - toward * 0.75, 13u).g,
        moment(turned - toward, 13u).b);

    outColor = vec4(decode_srgb(mix(forward, backward, between)), 1.0);
}
