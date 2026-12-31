#pragma once

#include "metal.hpp"

/** @brief Two metals tuned alike. They come and go when they are told, and breathe as they like. */
struct Pair {
    std::shared_ptr<Counter> gap = vega.Counter(seconds_to_samples(1.0));
    std::shared_ptr<Counter> turns = vega.Counter(3);

    std::shared_ptr<Polynomial> swell = vega.Polynomial([](double along) {
        return 0.15 + 0.85 * std::pow(std::sin(std::numbers::pi * along), 2);
    });

    std::shared_ptr<Polynomial> ebb = vega.Polynomial([](double swells) {
        return 1.05 - 0.75 * swells;
    });

    std::shared_ptr<Logic> half = vega.Logic(0.5) | Audio[{ 0, 1 }];

    double breath;
    double hard;

    bool on_the_left = false;

    Metal first;
    Metal second;
    std::shared_ptr<Node> sound;

    Pair(double hertz, double seconds, double tap)
        : breath(seconds)
        , hard(tap)
        , first(swell, hertz)
        , second(ebb, hertz)
        , sound((first.sound + second.sound) * vega.Constant(1.7))
    {
        sound | Audio[{ 0, 1 }];

        breathes();
        follows();
    }

    void breathes()
    {
        swell->set_input_node(gap);
        ebb->set_input_node(swell);

        gap->on_wrap([this](auto&) {
            const std::array parts { 0.22, 0.34, 0.44 };
            const std::array hairs { 0.011, -0.004, 0.018 };

            turns->process_sample();
            const auto now = turns->get_count();

            gap->set_modulo(seconds_to_samples(breath * parts[now]));

            first.toward = hairs[now];
            first.tap = first.here * hard;

            crosses();
        });
    }

    /** @brief Half way, the second one follows, and only half as far. */
    void follows()
    {
        half->exclude_output_from_graph();
        half->set_input_node(gap);

        half->on_change_to(true, [this](auto&) {
            second.toward = 0.5 * first.toward;
            second.tap = 0.7 * second.here * hard;
        });
    }

    void comes(double loud = 1.0)
    {
        first.wanted = loud;
        second.wanted = loud;
    }

    void goes() { comes(0.0); }

    void strikes(double how_hard)
    {
        first.tap = how_hard;
        second.tap = how_hard;
    }

    /** @brief Over to the other side, for as long as this breath is. */
    void crosses()
    {
        const double seconds = samples_to_seconds(gap->get_modulo());

        auto left = Kinesis::TimeMaps::linear(0.25, 1.0, seconds);
        auto right = Kinesis::TimeMaps::linear(1.0, 0.25, seconds);

        if (std::exchange(on_the_left, !on_the_left)) {
            std::swap(left, right);
        }

        route_node(sound, { { 0, left }, { 1, right } }, seconds);
    }
};
