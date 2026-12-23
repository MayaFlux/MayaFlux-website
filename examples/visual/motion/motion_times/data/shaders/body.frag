#version 460

layout(location = 0) in vec3 in_color;
layout(location = 2) in vec3 in_normal;
layout(location = 3) in vec3 in_placed_pos;
layout(location = 8) flat in vec4 in_eye;

layout(location = 0) out vec4 out_color;

const vec3 KEY_FROM = vec3(0.4, 0.85, 0.35);
const vec3 KEY = vec3(1.5, 1.3, 1.1);
const vec3 FILL = vec3(0.16, 0.24, 0.42);
const vec3 RIM = vec3(0.25, 0.5, 0.7);
const float WRAP = 0.4;
const float FILL_LEVEL = 0.6;
const float FILL_FALL = 0.4;
const float RIM_SHARPNESS = 3.0;
const float RIM_LEVEL = 0.5;
const float SHINE_LEVEL = 0.3;
const float SHINE_SHARPNESS = 40.0;
const float SHOULDER = 0.3;

void main()
{
    vec3 toward = normalize(in_eye.w > 0.0 ? in_eye.xyz - in_placed_pos : in_eye.xyz);
    vec3 n = normalize(in_normal);
    n = dot(n, toward) < 0.0 ? -n : n;
    vec3 key = normalize(KEY_FROM);
    float wrapped = max((dot(n, key) + WRAP) / (1.0 + WRAP), 0.0);
    vec3 light = KEY * wrapped * wrapped + FILL * (FILL_LEVEL - FILL_FALL * n.y);
    vec3 colour = in_color * light;
    colour += RIM * pow(1.0 - max(dot(n, toward), 0.0), RIM_SHARPNESS) * RIM_LEVEL;
    colour += vec3(SHINE_LEVEL) * pow(max(dot(n, normalize(key + toward)), 0.0), SHINE_SHARPNESS);
    out_color = vec4(colour / (1.0 + colour * SHOULDER), 1.0);
}
