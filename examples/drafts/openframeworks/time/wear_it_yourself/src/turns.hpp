#pragma once

#include "MayaFlux/MayaFlux.hpp"

#include "MayaFlux/Kinesis/Discrete/Dynamics.hpp"

/** How then, now and not yet hold each other back, and when now is too weak to be kept up. */
constexpr struct {
    std::array<double, 3> grows { 1.0, 1.0, 1.0 };
    std::array<double, 9> holds_back { 1.0, 0.5, 2.2, 2.2, 1.0, 0.5, 0.5, 2.2, 1.0 };
    std::array<double, 4> worn { 0.35, 0.22, 0.14,
        0.08 }; ///< below each, now is stepped more coarsely
} balance;

/**
 * @brief How strong each time is: then, now and not yet.
 *
 * Each holds back one of the others more than itself, so none of them wins. They take turns.
 * Like the world it is a plain value, so a copy can be run ahead to see whose turn comes.
 */
struct Turns {
    enum Time : uint8_t { THEN, NOW, NOT_YET };

    std::vector<double> strong { 0.4, 0.7, 0.9 };
    std::optional<Time> held; ///< by a hand, and stays where it is put

    void pass(double seconds)
    {
        const auto before = strong;
        Kinesis::Discrete::lotka_volterra_step(strong, balance.grows, balance.holds_back, seconds);
        for (double& one : strong) {
            one = std::max(one, 0.04);
        }
        if (held) {
            strong[*held] = before[*held];
        }
    }

    /** How well the past is kept, or the future seen: from 0 to 1. */
    [[nodiscard]] float keen(Time which) const
    {
        return Kinesis::map_clamped(strong[which], 0.05, 0.25, 0.0, 1.0);
    }

    /** How coarsely the present is stepped: from 0, which is well, to 4, which breaks it. */
    [[nodiscard]] int coarse() const
    {
        return std::ranges::count_if(
            balance.worn, [this](double least) { return strong[NOW] < least; });
    }

    /** Something out of the past has taken the place of the present. */
    void replaced()
    {
        strong[THEN] *= 0.5;
        strong[NOW] = 0.3;
    }
};
