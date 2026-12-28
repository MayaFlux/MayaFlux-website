#version 460
#extension GL_GOOGLE_include_directive : require
#include "marsh.glsl"

// The skin of a body, lit from inside by its own voice.

layout(location = 0) in vec3 in_place;
layout(location = 1) in vec3 in_normal;
layout(location = 2) in vec4 in_song;
layout(location = 3) in vec4 in_skin;
layout(location = 0) out vec4 out_color;

float hash(vec3 p)
{
    return fract(sin(dot(p, vec3(127.1, 311.7, 74.7))) * 43758.5453);
}

float noise(vec3 p)
{
    vec3 i = floor(p), f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    const vec3 x = vec3(1, 0, 0), y = vec3(0, 1, 0), z = vec3(0, 0, 1);
    vec4 low = vec4(hash(i), hash(i + x), hash(i + y), hash(i + x + y));
    vec4 up = vec4(hash(i + z), hash(i + x + z), hash(i + y + z), hash(i + x + y + z));
    vec4 m = mix(low, up, f.z);
    return mix(mix(m.x, m.y, f.x), mix(m.z, m.w, f.x), f.y);
}

// Close to, you see into it: cloudy flesh, and fine vessels that branch and thin out.
float inside(vec3 p)
{
    vec3 bent = p + 0.35 * vec3(noise(4.0 * p), noise(4.0 * p + 9.0), noise(4.0 * p + 17.0));
    float cloudy = 0.55 + 0.9 * (0.6 * noise(2.3 * bent) + 0.4 * noise(6.0 * bent));
    float thick = pow(1.0 - abs(2.0 * noise(4.5 * bent) - 1.0), 14.0);
    float thin = pow(1.0 - abs(2.0 * noise(13.0 * bent) - 1.0), 9.0);
    float finest = noise(70.0 * p);
    float vessels = 0.38 * thick * noise(3.0 * p + 5.0) + 0.22 * thin;
    return cloudy * (1.0 - vessels) * (0.93 + 0.14 * finest);
}

void main()
{
    vec3 to_eye = eye() - in_place;
    float away = length(to_eye);
    to_eye /= away;
    vec3 skin = in_skin.xyz;

    // Close to, it is not quite smooth. Far away that would only shimmer.
    float close = exp(-1.4 * away);
    float grain = noise(38.0 * skin) - 0.5;
    vec3 n = normalize(in_normal + 0.22 * close * grain * vec3(1.0, 0.3, -0.7));
    float edge = 1.0 - max(dot(n, to_eye), 0.0);

    // Low voices are amber and high ones are green.
    vec3 hue = colour_of(in_song.y);

    // On a flawed one the skin is thicker in places, and what comes through there is bruised.
    float thick = 0.65 * noise(2.6 * skin) + 0.35 * noise(7.0 * skin);
    float bruise = in_skin.w * smoothstep(0.48, 0.72, thick);
    hue = mix(hue, hue * vec3(0.45, 0.22, 0.40) + vec3(0.03, 0.0, 0.05), 0.8 * bruise);

    // Lit from inside: brightest where the skin is stretched and where the air swings hardest.
    float full = in_song.x;
    float through = mix(1.0, inside(skin), close);
    vec3 c = hue * full * (0.5 + 1.6 * in_song.z) * (1.15 - 0.55 * edge) * through;
    c += hue * full * full * pow(1.0 - edge, 3.0) * 1.2;
    c *= 0.75 + 2.6 * in_song.w;

    // What little light there is outside, on wet skin.
    c += vec3(0.018, 0.026, 0.040) * (0.35 + 0.65 * max(n.y, 0.0));
    c += vec3(0.05, 0.07, 0.10) * pow(edge, 4.0);
    float glint = pow(max(dot(reflect(-to_eye, n), normalize(vec3(-0.4, 0.8, -0.3))), 0.0), 60.0);
    c += vec3(0.10, 0.13, 0.17) * glint * (0.4 + 0.6 * close);

    out_color = seen(c, away);
}
