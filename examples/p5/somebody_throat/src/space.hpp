#pragma once

/** What is around it. Change a line, and it is somewhere else. */

namespace MayaFlux::Fields {
using namespace MayaFlux::ShaderCompat;

/** Where a place is, as the body knows it. */
const auto space = MF_FIELD(space, [](vec3 p) -> vec3 {
    return normalize(vec3(p.x, p.y, sin(p.z * 0.7f) + 0.3f)) * (2.3f - length(vec3(p.x, p.y, 0.0f)));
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
    { { 0.00F, 0.00F, 4.50F }, { 0.10F, 0.05F, 3.50F } },
    { { 0.10F, 0.00F, 0.50F }, { -0.10F, -0.05F, -0.50F } },
};
