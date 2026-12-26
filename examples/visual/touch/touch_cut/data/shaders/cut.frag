#version 460

layout(location = 0) in vec3 in_color;
layout(location = 1) in vec2 in_uv;
layout(location = 3) in float in_weight;
layout(location = 4) in float in_opacity;

/** The past of the film, then of the canvas, one kept moment to a layer. */
layout(set = 0, binding = 1) uniform sampler2DArray reel[2];

layout(location = 0) out vec4 out_color;

/** The layers of each reel, as the program's past.moments. */
const float MOMENTS = 240.0;

vec3 decoded(vec3 encoded)
{
    vec3 low = encoded / 12.92;
    vec3 high = pow(max((encoded + 0.055) / 1.055, vec3(0.0)), vec3(2.4));
    return mix(high, low, lessThanEqual(encoded, vec3(0.04045)));
}

/**
 * A weight below zero names a moment of the film or, past MOMENTS, of the canvas.
 * Any other vertex is its own colour. The canvas reel is kept as sRGB and reads
 * back linear; the film's holds encoded values.
 */
void main()
{
    if (in_weight > -0.5) {
        out_color = vec4(in_color, in_opacity);
        return;
    }

    float named = -in_weight - 1.0;
    vec3 seen = named < MOMENTS
        ? decoded(texture(reel[0], vec3(in_uv, named)).rgb)
        : texture(reel[1], vec3(in_uv, named - MOMENTS)).rgb;
    out_color = vec4(seen, in_opacity);
}
