#include "MayaFlux/MayaFlux.hpp"

void settings()
{
}

/** @brief One way a skin can swing. The same line, for any pitch and any length. */
std::shared_ptr<Polynomial> swing(double hertz, double seconds)
{
    const double rate = Config::get_sample_rate();
    const double turn = Kinesis::Discrete::radians_per_sample(hertz, rate);
    const double keep = Kinesis::Discrete::pole_radius_from_decay(seconds, rate);

    const double push = std::sin(turn);
    const double last = 2.0 * keep * std::cos(turn);
    const double before = -keep * keep;
    const double tight = -2.0 * turn * turn;

    return vega.Polynomial(
        [=](std::span<double> y) {
            return push * y[0]
                + last * y[1]
                + before * y[2]
                + tight * std::pow(y[1], 3);
        },
        PolynomialMode::RECURSIVE, 3);
}

void compose()
{
    auto tap = vega.Impulse(1.5, 0.1);

    tap->on_impulse([tap](auto&) {
        tap->set_amplitude(get_uniform_random(0.04, 0.28));
    });

    auto lowest = swing(76.0, 0.075);
    auto low = swing(312.0, 0.06);
    auto middle = swing(497.0, 0.042);
    auto high = swing(668.0, 0.034);
    auto rim = swing(905.0, 0.026);

    for (const auto& one : { lowest, low, middle, high, rim }) {
        one->set_input_node(tap);
    }

    lowest + low + middle + high + rim | Audio[{ 0, 1 }];
}
