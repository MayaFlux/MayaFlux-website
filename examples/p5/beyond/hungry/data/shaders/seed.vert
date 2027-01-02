#version 460

// Every seed asks the air where it is. Only those that fly are seen.

layout(set = 0, binding = 0) uniform View { mat4 view; mat4 projection; mat4 geometry; };
layout(set = 0, binding = 1, std430) readonly buffer Seeds { vec4 seeds[]; };
layout(set = 1, binding = 0, std430) readonly buffer Told { vec4 told[]; };
layout(location = 0) out vec3 colour;
layout(location = 1) out float round_;

void main()
{
    vec4 seed = seeds[gl_VertexIndex];
    vec4 seen = view * vec4(seed.xyz, 1.0);
    gl_Position = seed.w < 0.5 ? vec4(2.0, 2.0, 2.0, 1.0) : projection * seen;
    gl_PointSize = clamp(0.0045 * abs(projection[1][1]) * 0.5 * told[13].w / max(-seen.z, 0.01), 1.5, 0.042 * told[13].w);
    colour = seed.w > 1.5 ? vec3(0.86, 0.20, 0.07) : vec3(0.17, 0.18, 0.22);
    round_ = smoothstep(4.0, 9.0, gl_PointSize);
}
