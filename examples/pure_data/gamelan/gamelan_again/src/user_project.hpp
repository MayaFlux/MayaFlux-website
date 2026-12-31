#include "MayaFlux/MayaFlux.hpp"

void settings()
{
}

void compose()
{
    using namespace Nodes::Network;

    auto bell = vega.ModalNetwork(10, 250.0, ModalNetwork::Spectrum::INHARMONIC)
        | Audio[{ 0, 1 }];

    schedule_pattern(Kriya::recurring(std::vector { 0.15, 0.05, 0.1 }),
        [bell](double strength) { bell->excite(strength); },
        { 0.62 }, "strikes");
}
