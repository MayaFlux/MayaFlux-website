#include "metal.hpp"

void settings()
{
}

/** @brief Two of them, tuned alike. When one bends by a hair, something beats between them. */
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

    Metal first { swell, 740.0 };
    Metal second { ebb, 740.0 };

    Pair()
    {
        first.sound + second.sound | Audio[{ 0, 1 }];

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

            gap->set_modulo(seconds_to_samples(6.0 * parts[now]));

            first.toward = hairs[now];
            first.tap = 0.5;
        });
    }

    /** @brief Half way, the second one follows, and only half as far. */
    void follows()
    {
        half->exclude_output_from_graph();
        half->set_input_node(gap);

        half->on_change_to(true, [this](auto&) {
            second.toward = 0.5 * first.toward;
            second.tap = 0.35;
        });
    }
};

void compose()
{
    make_persistent<Pair>();
}
