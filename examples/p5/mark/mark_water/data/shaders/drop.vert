#version 460

// Every drop asks the water where it is.

layout(set = 0, binding = 0) uniform View {
    mat4 view;
    mat4 projection;
    mat4 geometry;
};
layout(set = 0, binding = 1, std430) readonly buffer Ink { vec4 ink[]; };

layout(location = 0) out vec3 lets_through;

void main()
{
    vec4 drop = ink[gl_VertexIndex];
    vec4 seen = view * vec4(drop.xyz, 1.0);
    gl_Position = drop.w < 0.0 ? vec4(2.0, 2.0, 2.0, 1.0) : projection * seen;
    float away = max(-seen.z, 0.05);
    gl_PointSize = clamp(8.8 / away, 2.0, 5.0);

    // Ink takes the red first, then the green, and the blue last. So it is blue where it is thin, and black where it is not.
    vec3 takes = mix(vec3(0.085, 0.050, 0.020), vec3(0.012, 0.075, 0.085), smoothstep(0.66, 0.74, drop.w));
    lets_through = 1.0 - takes * smoothstep(0.10, 0.5, away);
}
