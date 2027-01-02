#version 460
#extension GL_GOOGLE_include_directive : enable
#include "include/studio.glsl"

layout(location = 0) in vec3 corner;
layout(location = 2) in float body;
layout(location = 4) in vec3 normal;
layout(location = 0) out vec3 inside;      // the place on the stone, as the stone knows it
layout(location = 1) flat out vec3 face;
layout(location = 2) flat out uint which;
layout(location = 3) flat out vec3 looks;  // where you are, as the stone knows it

void main()
{
    which = uint(body + 0.5);
    vec4 place = places[2u * which];
    vec4 turned = places[2u * which + 1u];
    inside = corner;
    face = normal;
    looks = back(turned, eye() - place.xyz) / max(place.w, 1e-5);
    gl_Position = place.w > 0.0 ? projection * view * vec4(place.xyz + turn(turned, corner) * place.w, 1.0)
                                : vec4(2.0, 2.0, 2.0, 1.0);
}
