#include "MayaFlux/MayaFlux.hpp"

void settings()
{
}

void compose()
{
    auto skin = vega.Polynomial(
        [](std::span<double> y) {
            return 0.02 * y[0]
                + 1.99764 * y[1]
                - 0.99931 * y[2]
                - 0.01 * std::pow(y[1], 3);
        },
        PolynomialMode::RECURSIVE, 3);

    auto tap = vega.Impulse(1.5, 0.1);

    tap->on_impulse([tap](auto&) {
        tap->set_amplitude(get_uniform_random(0.1, 1.2));
    });

    tap >> skin | Audio[{ 0, 1 }];
}
