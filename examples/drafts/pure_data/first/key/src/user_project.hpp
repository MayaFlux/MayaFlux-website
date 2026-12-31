#include "MayaFlux/MayaFlux.hpp"

void settings()
{
}

void compose()
{
    using namespace Nodes::Network;

    const std::vector bar { 1.0, 2.34, 2.76, 4.75, 5.08, 5.91 };
    auto key = vega.ModalNetwork(bar, 250.0, 2.8) | Audio[{ 0, 1 }];

    schedule_pattern(Kriya::recurring(std::vector { 250.0, 331.0, 291.0, 331.0 }),
        [key](double pitch) {
            key->set({ .frequency = pitch });
            key->excite(0.15);
        },
        { 0.62 }, "strikes");
}
