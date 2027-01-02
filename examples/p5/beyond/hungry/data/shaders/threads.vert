#version 460
layout(location = 0) in vec3 corner;
layout(location = 0) out vec2 at;

void main()
{
    at = corner.xy;
    gl_Position = vec4(at, 0.0, 1.0);
}
