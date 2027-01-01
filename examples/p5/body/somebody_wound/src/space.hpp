#pragma once

/** What is around it. Change a line, and it is somewhere else. */

namespace MayaFlux::Fields {
using namespace MayaFlux::ShaderCompat;

/** Where a place is, as the body knows it. */
const auto space = MF_FIELD(space, [](vec3 p) -> vec3 {
    float a = p.y * 1.8f;
    return vec3(p.x * cos(a) - p.z * sin(a), p.y, p.x * sin(a) + p.z * cos(a));
});

/** What time it is there. */
const auto when = MF_FIELD_T(when, [](vec3 way, float t) -> float {
    return t;
});
}

/** @brief A place to stand, and what to look at from there. */
struct Stand {
    glm::vec3 from;
    glm::vec3 to;
};

/** @brief Where you go. */
const std::vector<Stand> way {
    { { 0.00F, 0.20F, 2.90F }, { 0.00F, 0.00F, 0.00F } },
    { { 1.90F, 0.70F, 1.90F }, { 0.00F, 0.00F, 0.00F } },
};
