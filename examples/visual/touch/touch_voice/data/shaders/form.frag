#version 460
layout(location = 0) in vec3 in_position;
layout(location = 1) in vec3 in_normal;
layout(location = 2) flat in vec3 in_eye;

/** The pitch along the voice and the stretch Voiced has selected, both laid along the height. */
layout(push_constant) uniform Tones {
    vec4 pitch[7];
    vec4 chosen;
} tones;

layout(location = 0) out vec4 out_color;

const float HEIGHT = 1.35;

float pitch_at(float up)
{
    float row = clamp(0.5 + 0.5 * up / HEIGHT, 0.0, 1.0) * 27.0;
    uint i = uint(row);
    uint j = min(i + 1u, 27u);
    return mix(tones.pitch[i / 4u][i % 4u], tones.pitch[j / 4u][j % 4u], fract(row));
}

void main()
{
    vec3 seen = normalize(in_eye - in_position);
    vec3 n = normalize(in_normal);
    n = dot(n, seen) < 0.0 ? -n : n;
    vec3 lamp = normalize(vec3(0.45, 0.8, 0.5));

    float note = pitch_at(in_position.y);
    float round_ = atan(in_position.z, in_position.x) / 6.2831853;
    vec3 hue = 0.5 + 0.5 * cos(6.2831853 * (note * 1.8 + round_ * 0.35 + vec3(0.0, 0.33, 0.67)));
    vec3 colour = pow(hue, vec3(2.2)) * (0.22 + 0.9 * max(dot(n, lamp), 0.0));
    colour += 0.45 * pow(max(dot(n, normalize(lamp + seen)), 0.0), 50.0);
    colour += 0.55 * hue * pow(1.0 - max(dot(n, seen), 0.0), 3.0);

    float up = 0.5 + 0.5 * in_position.y / HEIGHT;
    if (up >= tones.chosen.x && up <= tones.chosen.y) {
        colour = mix(colour, vec3(1.0, 0.78, 0.35), 0.55);
    }
    out_color = vec4(colour, 1.0);
}
