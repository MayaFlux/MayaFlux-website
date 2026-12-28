#version 460

// The skin of a body, lit from inside by its own voice.

layout(location = 0) in vec3 in_place;
layout(location = 1) in vec3 in_normal;
layout(location = 2) in vec4 in_song;
layout(location = 3) in vec4 in_skin;
layout(location = 0) out vec4 out_color;

layout(set = 0, binding = 0) uniform RenderTransformBlock {
    mat4 view;
    mat4 projection;
    mat4 geometry;
} transform;

// What the program tells every shader, once a frame.
//   0          you: where you stand, where you look, how fast you go
//   1          the marsh: its temper, the time, how closed in you are, how many live here
//   2  to 19   the air in the six horns, twelve places along each
//   20 to 25   the bulge and the dent of the pipe each horn is bad at
//   26 onward  every body, two at a time: where, how bright, how high; then how it moves,
//              how flawed it is, and which horn it is, with a half added while it plays
layout(std430, set = 1, binding = 0) readonly buffer Marsh { vec4 told[]; };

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
    return cloudy * (1.0 - 0.38 * thick * noise(3.0 * p + 5.0) - 0.22 * thin) * (0.93 + 0.14 * finest);
}

void main()
{
    vec3 eye = inverse(transform.view)[3].xyz - in_place;
    float away = length(eye);
    eye /= away;
    vec3 skin = in_skin.xyz;

    // Close to, it is not quite smooth. Far away that would only shimmer.
    float close = exp(-1.4 * away);
    float grain = noise(38.0 * skin) - 0.5;
    vec3 n = normalize(in_normal + 0.22 * close * grain * vec3(1.0, 0.3, -0.7));
    float edge = 1.0 - max(dot(n, eye), 0.0);

    // Low voices are amber and high ones are green.
    vec3 hue = mix(vec3(1.0, 0.42, 0.10), vec3(0.25, 0.95, 0.75), smoothstep(0.1, 0.9, in_song.y));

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
    float glint = pow(max(dot(reflect(-eye, n), normalize(vec3(-0.4, 0.8, -0.3))), 0.0), 60.0);
    c += vec3(0.10, 0.13, 0.17) * glint * (0.4 + 0.6 * close);

    c = mix(vec3(0.004, 0.007, 0.013), c, exp(-(0.085 + 0.075 * told[1].x) * away));
    c = c * (2.51 * c + 0.03) / (c * (2.43 * c + 0.59) + 0.14);
    out_color = vec4(c, 1.0);
}
