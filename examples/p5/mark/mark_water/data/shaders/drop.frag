#version 460

// It gives no light. It lets some of what is behind it through.

layout(location = 0) in vec3 lets_through;
layout(location = 0) out vec4 colour;

void main()
{
    float off = length(gl_PointCoord - 0.5) * 2.0;
    colour = vec4(mix(lets_through, vec3(1.0), smoothstep(0.6, 1.0, off)), 1.0);
}
