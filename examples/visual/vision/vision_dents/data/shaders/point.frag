#version 460

layout(location = 0) in vec4 in_color;
layout(location = 1) in vec2 in_uv;
layout(location = 2) in vec3 in_normal;
layout(location = 3) in vec4 in_tangent;
layout(location = 4) flat in uint in_held;

layout(location = 0) out vec4 out_colour;

layout(set = 0, binding = 2) uniform sampler2D film;
layout(set = 0, binding = 3) uniform sampler2D film_past;
layout(set = 0, binding = 4) uniform sampler2D film_future;

const float BEND = 4.5;
const float SPLIT = 0.3;
const float TIME_GAIN = 2.6;
const vec3 HUE_WELL = vec3(1.0, 0.62, 0.25);
const vec3 HUE_HILL = vec3(0.3, 0.7, 1.0);
const float STAIN_STRENGTH = 0.85;
const float STAIN_BRIGHTEN = 1.5;

vec3 decoded(vec3 encoded)
{
    return mix(encoded / 12.92, pow((encoded + 0.055) / 1.055, vec3(2.4)), step(vec3(0.04045), encoded));
}

/** @brief One colour channel of the film read through the dent: bent in space, and blended with the past or the future in time. */
float through(vec2 uv, vec2 bend, float blend, int channel)
{
    const vec2 at = uv + bend;
    const float present = texture(film, at)[channel];
    const float other = blend > 0.0 ? texture(film_past, at)[channel] : texture(film_future, at)[channel];
    return mix(present, other, abs(blend));
}

/**
 * @brief The film seen through the field.
 *
 * in_color holds the field's height and its slope. The slope bends where each point of the picture looks, a well drawing the
 * surroundings in like a lens and a hill pushing them out, and each colour channel is bent a little differently so the edge
 * of a dent splits into colour. The height decides how far the colour has been pulled in time: a hill shows the past and a
 * well the future, in proportion to its depth, so a ramp of height across the picture is a ramp of time. The stain is a hue
 * laid over the colour where a dent has been held long: amber under a well and blue under a hill.
 */
void main()
{
    const vec2 uv = in_uv;
    const float blend = clamp(in_color.x * TIME_GAIN, -1.0, 1.0);
    const vec2 bend = -in_color.yz * BEND;

    vec3 colour;
    colour.r = through(uv, bend * (1.0 - SPLIT), blend, 0);
    colour.g = through(uv, bend, blend, 1);
    colour.b = through(uv, bend * (1.0 + SPLIT), blend, 2);
    const float stain = in_color.w;
    const vec3 hue = stain < 0.0 ? HUE_WELL : HUE_HILL;
    colour *= mix(vec3(1.0), hue * STAIN_BRIGHTEN, clamp(abs(stain), 0.0, 1.0) * STAIN_STRENGTH);
    out_colour = vec4(decoded(colour), 1.0);
}
