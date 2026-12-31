#version 460

layout(location = 0) in vec3 in_color;
layout(location = 1) in vec2 in_uv;
layout(location = 3) in float in_weight;
layout(location = 4) in float in_opacity;

/** Every moment of the film, one to a layer. */
layout(set = 0, binding = 1) uniform sampler2DArray film;

layout(location = 0) out vec4 out_color;

vec3 decoded(vec3 encoded)
{
    vec3 low = encoded / 12.92;
    vec3 high = pow(max((encoded + 0.055) / 1.055, vec3(0.0)), vec3(2.4));
    return mix(high, low, lessThanEqual(encoded, vec3(0.04045)));
}

/** A weight below zero names a moment of the film. Any other vertex is its own colour. */
void main()
{
    if (in_weight > -0.5) {
        out_color = vec4(in_color, in_opacity);
        return;
    }
    vec3 seen = texture(film, vec3(in_uv, -in_weight - 1.0)).rgb;
    out_color = vec4(decoded(seen) * in_color, in_opacity);
}
