#include "MayaFlux/MayaFlux.hpp"

void settings()
{
}

void compose()
{
    using namespace Nodes::Network;

    auto near = [](double value, double spread) { return value * get_uniform_random(1.0 - spread, 1.0 + spread); };

    auto loose = [near](std::vector<double> seconds) {
        return [near, seconds](uint64_t) {
            auto next = seconds;
            for (auto& s : next) {
                s = near(s, 0.08);
            }
            return next;
        };
    };

    auto pipe = vega.DuctNetwork(0.28, [](double x) { return 0.006 + 0.05 * x; }) | Audio[{ 0, 1 }];
    (void)pipe->set_mouth_volume(1.3e-6);
    pipe->set({
        .scale = 1.25,
        .pressure = 0.0,
        .resonance = 2200.0,
        .reed_damping = 12000.0,
        .noise = 0.025,
        .reed_area = 1.46e-4,
        .closing_pressure = 3000.0,
        .opening = 2.0e-4,
        .width = 0.008,
    });

    std::vector<std::shared_ptr<WaveguideNetwork>> strings;
    for (const double pitch : { 98.0, 116.54, 130.81, 146.83 }) {
        auto string = vega.WaveguideNetwork(WaveguideNetwork::WaveguideType::STRING, near(pitch, 0.006)) | Audio[{ 0, 1 }];
        string->set_output_scale(0.68);
        strings.push_back(string);
    }

    auto& which = make_persistent(size_t { 0 });
    auto breathe = [pipe, near](double pressure) { pipe->set({ .pressure = near(pressure, 0.05) }); };
    auto pluck = [strings, &which, near](double place) {
        strings[which]->strike(near(place, 0.15), near(0.7, 0.3));
    };

    schedule_pattern(Kriya::recurring(std::vector<size_t> { 0, 2, 0, 3, 1 }),
        [&which](size_t next) { which = next; }, loose({ 2.3, 0.9, 1.6 }), "pitch");
    schedule_pattern(Kriya::recurring(std::vector { 0.12, 0.81, 0.47 }),
        pluck, loose({ 1.1, 0.4, 1.7 }), "string");
    schedule_pattern(Kriya::recurring(std::vector { 1700.0, 1900.0, 0.0, 2600.0, 0.0 }),
        breathe, loose({ 1.3, 0.7, 0.9, 0.4, 2.1 }), "breath");
    schedule_pattern(Kriya::recurring(std::vector { 0.28, 0.25, 0.28, 0.236 }),
        [pipe](double length) { (void)pipe->set_length(length * get_uniform_random(0.996, 1.004)); },
        loose({ 3.4, 1.8, 2.7 }), "bore", Vruta::ProcessingToken::FRAME_ACCURATE);
}
