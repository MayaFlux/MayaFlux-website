#include "MayaFlux/MayaFlux.hpp"

void settings()
{
}

void compose()
{
    using namespace Nodes::Network;

    auto bell = vega.ModalNetwork(10, 250.0, ModalNetwork::Spectrum::INHARMONIC)
        | Audio[{ 0, 1 }];

    schedule_pattern(Kriya::recurring(std::vector { 250.0, 331.0, 291.0, 331.0 }),
        [bell](double pitch) {
            bell->set({ .frequency = pitch });
            bell->excite(0.15);
        },
        { 0.62 }, "strikes");
}
