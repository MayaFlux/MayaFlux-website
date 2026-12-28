#version 460

layout(location = 0) in vec3 in_place;
layout(location = 1) in vec3 in_light;
layout(location = 0) out vec4 out_color;

layout(set = 0, binding = 0) uniform RenderTransformBlock {
    mat4 view;
    mat4 projection;
    mat4 geometry;
} transform;

// What the program tells every shader, once a frame.
//   0          you: where you stand, where you look, how fast you go
//   1          the marsh: its temper, the time, how closed in you are, how many live here
//   2  to 19   the air in the six horns, twelve places along each
//   20 to 25   the bulge and the dent of the pipe each horn is bad at
//   26 onward  every body, two at a time: where, how bright, how high; then how it moves,
//              how flawed it is, and which horn it is, with a half added while it plays
layout(std430, set = 1, binding = 0) readonly buffer Marsh { vec4 told[]; };

void main()
{
    float away = length(inverse(transform.view)[3].xyz - in_place);
    vec3 c = mix(vec3(0.004, 0.007, 0.013), in_light, exp(-(0.085 + 0.075 * told[1].x) * away));
    c = c * (2.51 * c + 0.03) / (c * (2.43 * c + 0.59) + 0.14);
    out_color = vec4(c, 1.0);
}
