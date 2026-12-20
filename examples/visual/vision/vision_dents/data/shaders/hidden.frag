#version 460

layout(location = 0) in vec2 fragTexCoord;
layout(location = 0) out vec4 outColor;

/** @brief Draws nothing: the pose stream's own picture is not shown, only what it finds. */
void main()
{
    discard;
}
