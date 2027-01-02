#pragma once

/** What is around it. Change a line, and it is somewhere else. */

namespace MayaFlux::Fields {
using namespace MayaFlux::ShaderCompat;

/**
 * Where the middle of a thread runs, in a cut through the ring. The body is one thread, six times round.
 * w is how far along it is, which of the three threads it is there, how torn, and when.
 */
const auto middle = MF_FIELD(middle, [](vec4 w) -> vec2 {
    // A rope goes twice round the ring, and winds round itself on the way. That is a knot.
    float a = 1.5f * w.x;
    vec2 at = vec2(cos(a), sin(a)) * (0.34f + 0.10f * w.z);

    // The rope is three threads, twisted. Torn, they let go of each other.
    a = a + 2.1666667f * w.x + 2.0943951f * w.y;
    at = at + vec2(cos(a), sin(a)) * (0.125f + 0.20f * w.z);

    // And they whip about. These waves fit the whole length, so the thread has no seam.
    float whole = (w.x + 12.5663706f * w.y) / 6.0f;
    vec2 whip = vec2(sin(whole * 19.0f + w.w * 2.3f), sin(whole * 23.0f - w.w * 1.9f));
    whip = whip + vec2(sin(whole * 53.0f - w.w * 4.1f), sin(whole * 47.0f + w.w * 3.7f)) * 0.35f;
    at = at + whip * (0.17f * w.z);
    return vec2(at.x < -0.45f ? -0.45f + (at.x + 0.45f) * 0.4f : at.x, at.y);
});

}

/** @brief How large the knot is. thread.glsl has the same numbers. */
constexpr struct {
    float ring = 0.85F; ///< how wide
    float thick = 0.118F; ///< how thick a thread
} knot;

/** @brief A place to stand, and what to look at from there. */
struct Stand {
    glm::vec3 from;
    glm::vec3 to;
};

/** @brief Where you go. */
const std::vector<Stand> way {
    { { 0.00F, 0.15F, 3.10F }, { 0.00F, 0.00F, 0.00F } },
    { { 1.10F, 0.60F, 2.75F }, { 0.00F, 0.00F, 0.00F } },
    { { 1.70F, 0.55F, 1.55F }, { 0.25F, 0.15F, 0.00F } },
    { { 0.95F, 1.10F, 1.35F }, { 0.20F, 0.40F, 0.00F } },
    { { -1.20F, 0.60F, 2.50F }, { 0.00F, 0.00F, 0.00F } },
};
