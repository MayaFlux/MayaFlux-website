#version 460
#extension GL_EXT_buffer_reference : require

layout(location = 0) in vec2 fragTexCoord;
layout(location = 0) out vec4 outColor;

layout(set = 0, binding = 1) uniform sampler2DArray textureArray;

layout(buffer_reference, std430) readonly buffer LayerWeights {
    float value[];
};

layout(push_constant) uniform PC {
    LayerWeights weights;
    uint layer_count;
    uint mode;
} pc;

vec3 hue_by_age(float age)
{
    return 0.5 + 0.5 * cos(6.28318 * (age + vec3(0.0, 0.33, 0.67)));
}

vec3 decode_srgb(vec3 encoded)
{
    vec3 low = encoded / 12.92;
    vec3 high = pow(max((encoded + 0.055) / 1.055, vec3(0.0)), vec3(2.4));
    return mix(high, low, lessThanEqual(encoded, vec3(0.04045)));
}

void main()
{
    vec3 painted = vec3(0.0);
    float covered = 0.0;
    float last = float(pc.layer_count - 1u);

    for (uint i = pc.layer_count - 1u; i >= 1u; --i) {
        vec3 older = texture(textureArray, vec3(fragTexCoord, float(i))).rgb;
        vec3 newer = texture(textureArray, vec3(fragTexCoord, float(i - 1u))).rgb;
        float change = dot(abs(older - newer), vec3(0.3333));
        float moved = smoothstep(0.05, 0.24, change);
        float light = dot(newer, vec3(0.299, 0.587, 0.114));
        vec3 ghost = mix(newer, hue_by_age(float(i) / last) * (0.3 + 1.2 * light), 0.7);
        painted = mix(painted, ghost, moved);
        covered = max(covered, moved);
    }

    vec3 now = texture(textureArray, vec3(fragTexCoord, 0.0)).rgb;
    vec3 shown = mix(now * 0.10, painted, covered);
    outColor = vec4(decode_srgb(clamp(shown, 0.0, 1.0)), 1.0);
}
