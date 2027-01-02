#pragma once

/** What is around it. Change a line, and it is somewhere else. */

namespace MayaFlux::Fields {
using namespace MayaFlux::ShaderCompat;

/** Where a place is, as the body knows it. */
const auto space = MF_FIELD(space, [](vec3 p) -> vec3 {
    return normalize(vec3(p.x, -p.z, 1.6f)) * (p.y + 1.9f);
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
    { { 0.30F, 0.25F, 2.60F }, { 0.10F, -0.45F, 1.40F } },
    { { 0.00F, -0.05F, 1.20F }, { -0.30F, -0.65F, 0.00F } },
    { { -0.45F, -0.22F, 0.72F }, { -0.20F, -0.70F, -0.35F } },
    { { 0.45F, 0.00F, 0.95F }, { -0.10F, -0.70F, -0.20F } },
};
