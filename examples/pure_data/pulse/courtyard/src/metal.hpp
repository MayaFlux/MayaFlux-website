#pragma once

#include "MayaFlux/MayaFlux.hpp"

/** @brief A piece of metal that rings as loudly as it is asked to, and takes its time over it. */
struct Metal {
    std::shared_ptr<Polynomial> hand;
    std::shared_ptr<Node> sound;

    double asked = 0.0; ///< how loud it should be
    double here = 0.0; ///< 0 is away, and 1 is all of it
    double wanted = 0.0;
    double tap = 0.0;

    double bend = 0.0; ///< in octaves, and never more than a hair
    double toward = 0.0;

    Metal(const std::shared_ptr<Node>& pressure, double hertz)
    {
        hand = vega.Polynomial([this](double presses) {
            here += 0.00002 * (wanted - here);
            asked = here * presses;
            bend += 0.00003 * (toward - bend);

            const double dust = 0.00001 * get_uniform_random(-1.0, 1.0);
            return std::exchange(tap, 0.0) + dust;
        });

        hand->set_input_node(pressure);

        double share = 0.16;

        for (const double one : Kinesis::Discrete::free_bar_series(4, hertz)) {
            auto ring = rings(one, share);
            ring->set_input_node(hand);

            sound = sound ? sound + ring : ring;
            share *= 0.55;
        }
    }

    /** @brief The same line. What it keeps depends on how loud it is, and should be. */
    std::shared_ptr<Polynomial> rings(double hertz, double share)
    {
        const double rate = Config::get_sample_rate();
        const double turn = Kinesis::Discrete::radians_per_sample(hertz, rate);

        return vega.Polynomial(
            [this, turn, share](std::span<double> y) {
                const double now = turn * std::exp2(bend);
                const double c = std::cos(now);
                const double s = std::sin(now);

                const double loud = std::hypot(y[1] - c * y[2], s * y[2]) / (s * share);
                const double keep = std::exp(0.0006 * (asked - loud));

                return share * s * y[0]
                    + 2.0 * keep * c * y[1]
                    - keep * keep * y[2];
            },
            PolynomialMode::RECURSIVE, 3);
    }
};
