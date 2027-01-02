#pragma once

#include "MayaFlux/MayaFlux.hpp"
#include "MayaFlux/SimulationIncludes.hpp"

// Where you are, and where your hand is.

constexpr struct {
    glm::uvec3 air { 128, 192, 128 }; ///< cells of air
    uint32_t seeds = 512; ///< this many times this many
    uint32_t side = 512; ///< grains along the ground
    uint32_t crumbs = 36; ///< what one shoot is drawn as
    uint32_t a_second = 30;
    size_t voices = 3 * (96 + 112 * 4 + 5); ///< what sounds, for three blocks
    float lens = 0.80F; ///< how wide you see, from top to bottom
} made;

struct World {
    float now = 0.0F;
    std::shared_ptr<Nexus::Locus> you;
    glm::vec2 window { 1280.0F, 720.0F };
    float pixels = 720.0F; ///< how many there are from top to bottom, which can be more
    glm::vec3 hand { -0.25F, 0.16F, 0.15F };
    glm::vec3 hand_was { -0.25F, 0.16F, 0.15F };
    glm::vec3 hand_goes { 0.0F };
    glm::vec2 pointer { 0.0F };
    float turns = 0.0F; ///< how hard the air goes round, and which way
    std::array<glm::vec3, 2> ears {};
    bool lights = false; ///< your hand sets alight what it touches
    std::vector<glm::vec4> told = std::vector<glm::vec4>(6);

    /** @brief Your hand is beside the knot, where you point. Circles round it turn the air. */
    void point(double x, double y)
    {
        const glm::vec2 next = (glm::vec2(x, window.y - y) * 2.0F - window) / window.y;
        circle(pointer.x * next.y - pointer.y * next.x);
        pointer = next;
        const auto placed = you->view()->read().first;
        const float high = std::tan(made.lens * 0.5F);
        const glm::vec3 eye { placed[3] };
        const auto ray = glm::vec3(placed[0]) * next.x * high + glm::vec3(placed[1]) * next.y * high
            - glm::vec3(placed[2]);
        const auto flat = glm::normalize(glm::vec3(placed[2].x, 0.0F, placed[2].z));
        hand = eye - ray * glm::dot(eye, flat) / glm::dot(ray, flat);
        hand.y = std::max(hand.y, 0.05F);
    }

    void circle(float much) { turns = glm::clamp(turns + 0.28F * much, -2.6F, 2.6F); }

    void go_on(float seconds)
    {
        now += seconds;
        turns *= 1.0F - 0.05F * seconds;
        const auto moved = glm::clamp((hand - hand_was) / seconds, -4.0F, 4.0F);
        hand_goes = glm::mix(hand_goes, moved, 0.35F);
        hand_was = hand;
        const auto placed = you->view()->read().first;
        const glm::vec3 stands { placed[3] };
        ears = { stands - 0.12F * glm::vec3(placed[0]), stands + 0.12F * glm::vec3(placed[0]) };
        const float high = std::tan(made.lens * 0.5F);
        told[0] = { now, seconds, now < 0.1F ? 1.0F : 0.0F, 0.0F };
        told[1] = { hand, lights ? 1.0F : 0.0F };
        told[2] = { glm::vec3(placed[3]), pixels };
        told[3] = placed[0] * high * (window.x / window.y);
        told[4] = placed[1] * high;
        told[5] = { 9.0F * hand_goes, turns };
    }
};
