#include "MayaFlux/MayaFlux.hpp"

void settings()
{
}

void compose()
{
    using namespace Nodes::Network;

    auto bell = vega.ModalNetwork(10, 250.0, ModalNetwork::Spectrum::INHARMONIC)
        | Audio[{ 0, 1 }];

    bell->excite(0.15);
}
