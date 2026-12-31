#pragma once

#include "MayaFlux/MayaFlux.hpp"

/**
 * @brief Two skins. The right one is loaded in the middle, so that its overtones line up with home.
 *        The left one is low, and is pushed with the heel of the hand while it rings.
 */
struct Skins {
    std::shared_ptr<Nodes::Network::ModalNetwork> right, left;
    double push = 0.0; ///< How far the heel still has to go

    Skins()
    {
        right = vega.ModalNetwork(std::vector { 1.0, 2.0, 3.01, 4.02, 5.05, 6.1 }, 293.7, 0.5)
            | Audio[{ 0, 1 }];
        left = vega.ModalNetwork(std::vector { 1.0, 1.61, 2.24, 2.9 }, 84.0, 0.42)
            | Audio[{ 0, 1 }];
    }

    /** @brief On the rim: bright, and the lowest tone kept down by a finger. */
    void na(double how) { strike(right, { 0.05, 0.4, 0.5, 0.2, 0.12, 0.08 }, how); }

    /** @brief Further in: rounder, and it rings. */
    void tin(double how) { strike(right, { 0.28, 0.42, 0.14, 0.05, 0.02, 0.0 }, how); }

    /** @brief A closed one. The hand stays where it is. */
    void te(double how)
    {
        right->damp(0.1);
        strike(right, { 0.02, 0.03, 0.05, 0.12, 0.16, 0.18 }, 0.4 * how);
    }

    /** @brief The left hand, and the heel that bends it upwards. */
    void ge(double how)
    {
        push = 1.0;
        strike(left, { 0.75, 0.22, 0.1, 0.05 }, how);
    }

    void strike(const std::shared_ptr<Nodes::Network::ModalNetwork>& skin,
        const std::vector<double>& parts, double how)
    {
        for (size_t i = 0; i < parts.size(); ++i) {
            skin->excite_mode(i, 0.3 * how * parts[i] * get_uniform_random(0.85, 1.0));
        }
    }

    void go_on()
    {
        push *= 0.93;
        left->set_fundamental(98.0 - 24.0 * push);
    }
};
