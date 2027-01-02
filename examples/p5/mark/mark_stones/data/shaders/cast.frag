#version 460
layout(location = 0) in vec3 lets_through;
layout(location = 0) out vec4 colour;

void main() { colour = vec4(lets_through, 1.0); }
