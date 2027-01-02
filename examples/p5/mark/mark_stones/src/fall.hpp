#pragma once

#include "stone.hpp"

/** What a stone does when nothing holds it: it falls, turns, knocks against others, and lies still. */

struct Body {
    std::vector<glm::vec3> corners; ///< from its middle
    float round = 0.0F; ///< how far it reaches, when it is one large
    glm::vec3 at { 0.0F };
    glm::quat turned { 1.0F, 0.0F, 0.0F, 0.0F };
    glm::vec3 goes { 0.0F };
    glm::vec3 spins { 0.0F };
    float size = 0.0F; ///< nothing of it is there at 0
    glm::vec3 was { 0.0F }; ///< where it was one picture ago
    glm::quat faced { 1.0F, 0.0F, 0.0F, 0.0F }; ///< and how it was turned
    float waits = 0.0F; ///< until it falls
    float still = 0.0F; ///< how long it has lain still
    bool free = false;
    float hit = 0.0F; ///< how hard it met the floor just now

    [[nodiscard]] float room() const { return round * size; }
};

constexpr struct {
    float pulls = 5.5F; ///< how strongly things fall
    float bounce = 0.22F;
    float rubs = 0.55F;
    int times = 4; ///< how often in one picture
} floor_;

/** @brief Lets a body meet the floor with its lowest corner. */
inline void meet_floor(Body& b)
{
    glm::vec3 lowest(0.0F);
    for (const auto& c : b.corners) {
        const auto r = b.turned * c * b.size;
        if (r.y < lowest.y)
            lowest = r;
    }
    const float deep = -(b.at.y + lowest.y);
    if (deep <= 0.0F)
        return;
    b.at.y += deep;
    const float inertia = 0.4F * b.room() * b.room();
    const auto push = [&](glm::vec3 way, float how) {
        b.goes += way * how;
        b.spins += glm::cross(lowest, way * how) / inertia;
    };
    const auto moves = [&] { return b.goes + glm::cross(b.spins, lowest); };
    const auto weight = [&](glm::vec3 way) {
        const auto arm = glm::cross(lowest, way);
        return 1.0F + glm::dot(arm, arm) / inertia;
    };
    const glm::vec3 up { 0.0F, 1.0F, 0.0F };
    const float down = moves().y;
    if (down >= 0.0F)
        return;
    b.hit = std::max(b.hit, -down);
    const float lift = -(1.0F + (down < -0.4F ? floor_.bounce : 0.0F)) * down / weight(up);
    push(up, lift);
    auto slides = moves();
    slides.y = 0.0F;
    const float quick = glm::length(slides);
    if (quick > 1e-4F)
        push(-slides / quick, std::min(quick / weight(slides / quick), floor_.rubs * lift));
}

/** @brief Two that are in the same place push each other out of it. */
inline void meet(Body& a, Body& b)
{
    const auto gap = b.at - a.at;
    const float room = a.room() + b.room();
    const float away = glm::length(gap);
    if (away >= room || away < 1e-5F)
        return;
    const auto way = gap / away;
    const float heavy = std::pow(b.room(), 3.0F);
    const float part = heavy / (heavy + std::pow(a.room(), 3.0F));
    a.at -= way * (room - away) * part * 0.5F;
    b.at += way * (room - away) * (1.0F - part) * 0.5F;
    a.spins *= 0.97F; // they rub
    b.spins *= 0.97F;
    const float meets = glm::dot(b.goes - a.goes, way);
    if (meets < 0.0F) {
        a.goes += way * meets * part * 1.1F;
        b.goes -= way * meets * (1.0F - part) * 1.1F;
        if (meets < -0.4F)
            a.still = b.still = 0.0F;
    }
}

/** @brief All of them, for one picture. */
inline void fall(std::vector<Body>& bodies, float seconds)
{
    const float step = seconds / floor_.times;
    std::vector<uint32_t> loose;
    for (uint32_t n = 0; n < bodies.size(); ++n) {
        auto& b = bodies[n];
        b.hit = 0.0F;
        if (b.waits > 0.0F && (b.waits -= seconds) <= 0.0F)
            b.free = true;
        if (b.free && b.size > 0.0F)
            loose.push_back(n);
    }
    std::unordered_map<uint64_t, std::vector<uint32_t>> near;
    const auto cell = [](glm::vec3 p) { return glm::ivec3(glm::floor(p / 0.16F)) + 4096; };
    const auto key = [](glm::ivec3 c) {
        return (uint64_t(c.x) << 40) | (uint64_t(c.y) << 20) | uint64_t(c.z);
    };
    for (const auto n : loose)
        near[key(cell(bodies[n].at))].push_back(n);

    for (int time = 0; time < floor_.times; ++time) {
        for (const auto n : loose) {
            auto& b = bodies[n];
            if (b.still > 0.3F)
                continue;
            b.goes.y -= floor_.pulls * step;
            b.at += b.goes * step;
            const float turn = glm::length(b.spins);
            if (turn > 1e-4F)
                b.turned = glm::normalize(glm::angleAxis(turn * step, b.spins / turn) * b.turned);
            b.spins *= 1.0F - 0.9F * step;
        }
        for (const auto n : loose) {
            const auto c = cell(bodies[n].at);
            for (int k = 0; k < 27; ++k) {
                const auto there = near.find(key(c + glm::ivec3(k % 3, k / 3 % 3, k / 9) - 1));
                if (there == near.end())
                    continue;
                for (const auto other : there->second)
                    if (other > n)
                        meet(bodies[n], bodies[other]);
            }
        }
        for (const auto n : loose)
            meet_floor(bodies[n]);
    }
    for (const auto n : loose) {
        auto& b = bodies[n];
        const bool quiet = glm::distance(b.at, b.was) < 0.15F * seconds
            && std::abs(glm::dot(b.turned, b.faced)) > 0.9997F;
        b.still = quiet ? b.still + seconds : 0.0F;
        if (b.still > 0.3F)
            b.goes = b.spins = glm::vec3(0.0F);
        b.was = b.at;
        b.faced = b.turned;
    }
}
