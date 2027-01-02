#version 460

// One grain of the ground, as large as the room it has, however near you are.

layout(set = 0, binding = 0) uniform View { mat4 view; mat4 projection; mat4 geometry; };
layout(set = 1, binding = 0, std430) readonly buffer Told { vec4 told[]; };
layout(location = 0) in vec3 place;
layout(location = 1) in vec3 tint;
layout(location = 3) in vec2 lives; // how alive, and how ripe
layout(location = 0) out vec3 colour;
layout(location = 1) out float round_;

void main()
{
    vec4 seen = view * vec4(place, 1.0);
    gl_Position = projection * seen;
    float wide = mix(0.0042, 0.0062, lives.x);
    gl_PointSize = clamp(wide * abs(projection[1][1]) * 0.5 * told[13].w / max(-seen.z, 0.01), 1.5, 0.0625 * told[13].w);
    colour = tint;
    round_ = smoothstep(4.0, 9.0, gl_PointSize);
}
