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

    auto pipe = vega.DuctNetwork(0.33, [](double x) { return 0.006 + 0.05 * x; }) | Audio[{ 0, 1 }];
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
    for (const double pitch : { 87.31, 110.0, 130.81, 155.56 }) {
        auto string = vega.WaveguideNetwork(WaveguideNetwork::WaveguideType::STRING, near(pitch, 0.006)) | Audio[{ 0, 1 }];
        string->set_output_scale(0.68);
        strings.push_back(string);
    }

    auto& which = make_persistent(size_t { 0 });
    auto breathe = [pipe, near](double pressure) { pipe->set({ .pressure = near(pressure, 0.05) }); };
    auto& coupled = make_persistent(false);

    auto loudness = [](const auto& network) {
        const auto block = network->get_audio_buffer();
        double sum = 0.0;
        if (block) {
            for (const double s : *block) {
                sum += std::abs(s);
            }
        }
        return block && !block->empty() ? sum / block->size() : 0.0;
    };

    auto pluck = [strings, pipe, &coupled, &which, loudness, near](double place) {
        const bool blown = coupled && loudness(pipe) > 0.04;
        strings[blown ? strings.size() - 1 : which]->strike(near(place, 0.15), near(0.7, 0.3));
        if (coupled) {
            pipe->set({ .pressure = near(1500.0 + 1400.0 * place, 0.05) });
        }
    };

    schedule_pattern(Kriya::recurring(std::vector<size_t> { 1, 1, 3, 0, 2, 3 }),
        [&which](size_t next) { which = next; }, loose({ 1.4, 0.6, 3.1 }), "pitch");
    schedule_pattern(Kriya::recurring(std::vector { 0.7, 0.2, 0.55, 0.9 }),
        pluck, loose({ 0.35, 0.35, 1.9, 0.8 }), "string");
    schedule_pattern(Kriya::recurring(std::vector { 2000.0, 0.0, 1750.0, 2700.0 }),
        breathe, loose({ 0.8, 1.6, 0.5, 1.1 }), "breath");
    schedule_pattern(Kriya::recurring(std::vector { 1, 0 }),
        [&coupled](int on) { coupled = on == 1; }, loose({ 5.0, 2.5, 3.5 }), "listening");
    schedule_pattern(Kriya::recurring(std::vector { 0.33, 0.294, 0.352, 0.311 }),
        [pipe](double length) { (void)pipe->set_length(length * get_uniform_random(0.996, 1.004)); },
        loose({ 2.2, 4.1, 1.3 }), "bore", Vruta::ProcessingToken::FRAME_ACCURATE);
}
