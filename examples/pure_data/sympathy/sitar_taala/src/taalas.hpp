#pragma once

#include "MayaFlux/MayaFlux.hpp"

/**
 * @brief How many matras each part of a cycle has, and which parts are empty.
 *
 * As with the ragas this is the least that can be written down. What is struck inside each part is
 * not here. Correct these, or put your own beside them.
 */
struct Taala {
    std::string name;
    glm::vec3 color;
    std::vector<int> parts;
    std::vector<bool> empty;
    int times = 1; ///< A short one goes round more than once before the phrases come back

    int total() const { return times * std::reduce(parts.begin(), parts.end()); }
};

const std::vector<Taala> taalas {
    { "Teental", { 1.0F, 0.74F, 0.35F }, { 4, 4, 4, 4 }, { false, false, true, false } },
    { "Jhaptal", { 0.5F, 0.85F, 0.75F }, { 2, 3, 2, 3 }, { false, false, true, false }, 2 },
    { "Rupak", { 0.8F, 0.6F, 1.0F }, { 3, 2, 2 }, { true, false, false }, 2 },
    { "Ektal", { 1.0F, 0.55F, 0.55F }, { 2, 2, 2, 2, 2, 2 },
        { false, true, false, true, false, false } },
};

/** @brief The time everybody shares. It goes round, and nobody strikes it. */
struct Round {
    std::atomic<size_t> taala { 0 };
    std::atomic<double> matra { 0.4 }; ///< Seconds
    std::atomic<double> at { 0.0 }; ///< Matras since sam

    const Taala& turns() const { return taalas[taala]; }
    double total() const { return turns().total(); }

    /** @brief Matras from now until a place in the round. */
    double until(double place) const
    {
        const double far = std::fmod(place - at + 2.0 * total(), total());
        return far > 0.0 ? far : total();
    }

    void go_on(double seconds) { at = std::fmod(at + seconds / matra, total()); }
};
