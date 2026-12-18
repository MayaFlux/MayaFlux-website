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

vec2 turn(vec2 p, float angle)
{
    float c = cos(angle);
    float s = sin(angle);
    return vec2(c * p.x - s * p.y, s * p.x + c * p.y);
}

mat2 cell_axes(int cell)
{
    if (cell == 1) return mat2(0.0, -1.0, 1.0, 0.0);
    if (cell == 2) return mat2(1.0, 0.5, -0.5, 1.0);
    if (cell == 3) return mat2(-1.0, 0.0, 0.0, 1.0);
    return mat2(1.0, 0.0, 0.0, 1.0);
}

uint cell_moment(int cell)
{
    if (cell == 1) return 12u;
    if (cell == 2) return 20u;
    if (cell == 3) return 28u;
    return 0u;
}

void main()
{
    vec2 uv = fragTexCoord;
    float clock = layerData[0].x;

    float phase = 0.5 + 0.5 * sin(clock * 0.52 - 1.5708);
    float t = smoothstep(0.12, 0.88, phase);
    float mid = 4.0 * t * (1.0 - t);

    vec2 p = uv - 0.5;
    float reach = 1.0 - smoothstep(0.0, 0.8, length(p));
    p = turn(p, mid * 6.5 * reach * sign(sin(clock * 0.52)));
    p = mix(p, vec2(p.y, -0.5 * p.x) * 1.6, 0.55 * mid);
    p += mid * 0.07 * vec2(sin(p.y * 9.0 + clock), cos(p.x * 9.0 - clock));

    vec2 q = (p + 0.5) * mix(2.0, 1.0, t);
    ivec2 index = ivec2(floor(q));
    vec2 local = fract(q);
    int cell = (index.x & 1) + 2 * (index.y & 1);

    vec2 inside = cell_axes(cell) * (local - 0.5) + 0.5;
    local = mix(local, inside, mid);
    local = (local - 0.5) * (1.0 + 0.7 * mid) + 0.5;

    uint moment_here = cell_moment(cell);
    vec3 shown = vec3(
        moment(local + mid * 0.012, moment_here).r,
        moment(local, moment_here).g,
        moment(local - mid * 0.012, moment_here).b);

    outColor = vec4(decode_srgb(shown), 1.0);
}
