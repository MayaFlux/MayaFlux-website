#version 460

layout(location = 0) in vec3 frag_position;
layout(location = 1) in vec3 frag_normal;
layout(location = 2) flat in vec3 eye;

layout(location = 0) out vec4 out_color;

const vec3 KEY = normalize(vec3(-0.6, 0.7, 0.45));
const vec3 BRONZE = vec3(0.20, 0.13, 0.085);
const vec3 WARM = vec3(1.0, 0.9, 0.76);
const vec3 COOL = vec3(0.16, 0.30, 0.55);

void main()
{
    vec3 view = normalize(eye - frag_position);
    vec3 n = normalize(frag_normal);
    n = dot(n, view) < 0.0 ? -n : n;
    float key = max(dot(n, KEY), 0.0);
    float gloss = pow(max(dot(n, normalize(KEY + view)), 0.0), 40.0);
    float rim = pow(1.0 - max(dot(n, view), 0.0), 3.0);
    float grain = fract(sin(dot(floor(frag_position * 90.0), vec3(12.9, 78.2, 37.7))) * 43758.5);
    vec3 lit = BRONZE * (0.16 + 1.5 * key) * (0.9 + 0.2 * grain)
        + WARM * 0.35 * gloss + COOL * 0.5 * rim;
    out_color = vec4(lit, 1.0);
}
