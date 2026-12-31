#include "MayaFlux/MayaFlux.hpp"

void settings()
{
}

void compose()
{
    auto skin = vega.Polynomial(
        Kinesis::Discrete::weighted_sum,
        PolynomialMode::RECURSIVE, 3,
        std::vector { 0.02, 1.99764, -0.99931 });

    vega.Impulse(1.0) >> skin | Audio[{ 0, 1 }];
}
