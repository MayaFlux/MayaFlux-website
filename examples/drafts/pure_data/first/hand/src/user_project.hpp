#include "MayaFlux/MayaFlux.hpp"

void settings()
{
}

void compose()
{
    using namespace Nodes::Network;

    const std::vector bar { 1.0, 2.34, 2.76, 4.75, 5.08, 5.91 };
    std::vector<std::shared_ptr<ModalNetwork>> keys;
    for (const double pitch : { 250.0, 291.0, 331.0, 383.1, 439.1, 500.0 }) {
        keys.push_back(vega.ModalNetwork(bar, pitch, 2.8) | Audio[{ 0, 1 }]);
    }

    const std::vector<size_t> line { 0, 2, 1, 2, 0, 2, 1, 2, 3, 4, 3, 2, 1, 3, 2, 1 };
    schedule_pattern(Kriya::recurring(line),
        [keys](size_t which) {
            for (auto& key : keys) {
                key->set({ .decay = 0.05 });
            }
            keys[which]->set({ .decay = 1.0 });
            keys[which]->excite(0.12);
        },
        { 0.62 }, "line");
}
