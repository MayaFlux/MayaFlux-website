#include "MayaFlux/MayaFlux.hpp"

void settings()
{
}

/** @brief A reed on a cone, and a breath that does not end. */
void compose()
{
    auto shehnai = vega.DuctNetwork(0.443, std::vector { 0.004, 0.0062, 0.0095, 0.016 })
        | Audio[{ 0, 1 }];

    shehnai->set({ .scale = 0.2, .pressure = 1400.0, .smoothing = 0.02, .resonance = 2900.0,
        .reed_damping = 8000.0, .noise = 0.08, .noise_cutoff = 5000.0, .reed_area = 1.46e-4,
        .lip = 0.25, .closing_pressure = 2600.0 });
}
