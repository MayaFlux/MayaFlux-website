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

    auto pipe = vega.DuctNetwork(0.34, [](double x) { return 0.006 + 0.05 * x; }) | Audio[{ 0, 1 }];
    (void)pipe->set_mouth_volume(1.3e-6);
    pipe->set({
        .scale = 0.7,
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
    for (const double pitch : { 55.0, 82.41, 123.47, 185.0 }) {
        auto string = vega.WaveguideNetwork(WaveguideNetwork::WaveguideType::STRING, near(pitch, 0.006)) | Audio[{ 0, 1 }];
        string->set_output_scale(0.36);
        strings.push_back(string);
    }

    auto& which = make_persistent(size_t { 0 });
    auto breathe = [pipe, near](double pressure) { pipe->set({ .pressure = near(pressure, 0.05) }); };
    auto pluck = [strings, &which, near](double place) {
        strings[which]->strike(near(place, 0.15), near(0.7, 0.3));
    };

    schedule_pattern(Kriya::recurring(std::vector<size_t> { 0, 3, 1, 2, 0 }),
        [&which](size_t next) { which = next; },
        Kinesis::TimeMap { .fn = [near, path = Kinesis::TimeMaps::exponential(1.7, 0.008, 26.0)](const double& t) {
            return near(path(t), 0.12);
        } },
        "pitch");
    schedule_pattern(Kriya::recurring(std::vector { 0.2, 0.9, 0.35, 0.6 }),
        pluck,
        Kinesis::TimeMap { .fn = [near, path = Kinesis::TimeMaps::exponential(0.5, 0.002, 30.0)](const double& t) {
            return near(path(t), 0.12);
        } },
        "string");
    schedule_pattern(Kriya::recurring(std::vector { 1800.0, 0.0, 2700.0, 1650.0, 0.0 }),
        breathe,
        Kinesis::TimeMap { .fn = [near, path = Kinesis::TimeMaps::exponential(0.8, 0.011, 31.0)](const double& t) {
            return near(path(t), 0.12);
        } },
        "breath");
    schedule_pattern(Kriya::recurring(std::vector { 2300.0, 85.0, 3000.0, 420.0 }),
        [pipe](double v) { pipe->set({ .resonance = v }); },
        Kinesis::TimeMap { .fn = [near, path = Kinesis::TimeMaps::exponential(1.3, 0.014, 34.0)](const double& t) {
            return near(path(t), 0.12);
        } },
        "reed");
    schedule_pattern(Kriya::recurring(std::vector { 0.34, 0.286, 0.382, 0.255, 0.303 }),
        [pipe](double length) { (void)pipe->set_length(length * get_uniform_random(0.996, 1.004)); },
        loose({ 1.2, 0.4, 0.7, 0.15, 0.09 }), "bore", Vruta::ProcessingToken::FRAME_ACCURATE);
}
