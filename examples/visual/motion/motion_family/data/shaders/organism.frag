#version 460

layout(location = 0) in vec3 in_color;
layout(location = 1) in vec2 in_uv;
layout(location = 2) in vec3 in_placed_pos;
layout(location = 7) in vec3 in_normal;
layout(location = 8) flat in vec4 in_eye;

layout(location = 0) out vec4 out_color;

const vec3 KEY_FROM = vec3(0.55, 0.7, 0.45);
const vec3 KEY = vec3(1.7, 1.42, 1.15);
const vec3 FILL_FROM = vec3(-0.8, -0.15, 0.3);
const vec3 FILL = vec3(0.14, 0.26, 0.48);
const vec3 RIM = vec3(0.22, 0.52, 0.72);

void main()
{
    vec3 toward = normalize(in_eye.w > 0.0 ? in_eye.xyz - in_placed_pos : in_eye.xyz);
    vec3 n = normalize(in_normal);
    bool inside = dot(n, toward) < 0.0;
    if (inside) {
        n = -n;
    }

    float hollow = clamp(in_uv.x, -1.0, 1.0);
    float open = mix(1.0, 0.18, smoothstep(0.0, 0.7, hollow));

    vec3 key = normalize(KEY_FROM);
    float facing = max(dot(n, key), 0.0);
    float wrapped = max((dot(n, key) + 0.55) / 1.55, 0.0);
    vec3 light = KEY * mix(wrapped * wrapped, facing, 0.55) + FILL * max(dot(n, normalize(FILL_FROM)), 0.0);
    light += vec3(0.05, 0.055, 0.08) * (0.6 + 0.4 * n.y);

    vec3 colour = in_color * (inside ? 0.35 : 1.0) * light * open;
    float edge = pow(1.0 - max(dot(n, toward), 0.0), 3.0);
    colour += RIM * edge * 0.5 * open;
    colour += in_color * vec3(1.4, 0.7, 0.5) * pow(max(dot(-toward, key), 0.0) * 0.7 + 0.3, 2.0) * edge;
    colour += pow(max(dot(n, normalize(key + toward)), 0.0), 48.0) * vec3(0.35, 0.3, 0.26) * open;
    colour += in_color * smoothstep(0.35, 0.95, in_uv.y) * 1.3;

    out_color = vec4(colour / (1.0 + colour * 0.35), 1.0);
}
