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
    for (const double pitch : { 73.42, 98.0, 110.0, 164.81 }) {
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

    schedule_pattern(Kriya::recurring(std::vector<size_t> { 0, 2, 1, 0, 3 }),
        [&which](size_t next) { which = next; }, loose({ 1.9, 1.2, 2.6 }), "pitch");
    schedule_pattern(Kriya::recurring(std::vector { 0.12, 0.81, 0.47 }),
        pluck, loose({ 1.5, 0.45, 2.2 }), "string");
    schedule_pattern(Kriya::recurring(std::vector { 0.28, 0.264, 0.314, 0.249 }),
        [pipe](double length) { (void)pipe->set_length(length * get_uniform_random(0.996, 1.004)); },
        loose({ 4.6, 2.9, 1.7, 3.2 }), "bore", Vruta::ProcessingToken::FRAME_ACCURATE);

    auto& form = make_persistent<Kriya::EventChain>(get_scheduler(), "form");
    form.then([breathe, loose]() {
            schedule_pattern(Kriya::recurring(std::vector { 1650.0, 0.0, 1850.0, 2500.0, 0.0, 1700.0 }),
                breathe, loose({ 1.8, 0.5, 1.1, 0.6, 1.4, 0.9 }), "breath");
        },
            5.0)
        .then([&coupled, loose]() {
            schedule_pattern(Kriya::recurring(std::vector { 1, 0 }),
                [&coupled](int on) { coupled = on == 1; }, loose({ 3.0, 4.5 }), "listening");
        },
            8.0)
        .then([pluck, breathe, near, loose]() {
            schedule_pattern(Kriya::recurring(std::vector { 0.15, 0.85, 0.4, 0.65 }), pluck,
                Kinesis::TimeMap { .fn = [near, closing = Kinesis::TimeMaps::exponential(0.7, 0.06, 11.0)](const double& t) {
                    return near(closing(t), 0.2);
                } },
                "string");
            schedule_pattern(Kriya::recurring(std::vector { 2600.0, 0.0, 2850.0, 1750.0 }),
                breathe, loose({ 0.29, 0.13, 0.77, 0.21 }), "breath");
        },
            10.0)
        .then([pluck, breathe, near, loose]() {
            cancel_task("string");
            schedule_pattern(Kriya::recurring(std::vector { 0.5, 0.08 }),
                pluck, loose({ 2.7, 4.9 }), "string");
            schedule_pattern(Kriya::recurring(std::vector { 1700.0, 0.0 }),
                breathe, loose({ 3.4, 2.2 }), "breath");
        },
            12.0)
        .then([]() {
            cancel_task("string");
            cancel_task("breath");
            cancel_task("listening");
            cancel_task("pitch");
            cancel_task("bore");
        },
            11.0)
        .then([pipe]() { pipe->set({ .pressure = 0.0 }); }, 0.5);
    form.start();
}
