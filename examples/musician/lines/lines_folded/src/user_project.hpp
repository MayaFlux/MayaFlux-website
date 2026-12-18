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

    auto pipe = vega.DuctNetwork(0.26, [](double x) { return 0.006 + 0.05 * x; }) | Audio[{ 0, 1 }];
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
    for (const double pitch : { 92.5, 103.83, 138.59, 174.61 }) {
        auto string = vega.WaveguideNetwork(WaveguideNetwork::WaveguideType::STRING, near(pitch, 0.006)) | Audio[{ 0, 1 }];
        string->set_output_scale(0.68);
        strings.push_back(string);
    }

    pipe->set_output_mode(OutputMode::AUDIO_COMPUTE);
    for (const auto& string : strings) {
        string->set_output_mode(OutputMode::AUDIO_COMPUTE);
    }

    auto fold = [strings, past = std::vector<double>(7919), at = size_t { 0 }](
                             const std::shared_ptr<Buffers::AudioBuffer>& buffer) mutable {
        auto& data = buffer->get_data();
        for (size_t i = 0; i < data.size(); ++i) {
            double struck = 0.0;
            for (const auto& string : strings) {
                if (const auto block = string->get_node_audio_buffer(0); block && i < block->size()) {
                    struck += (*block)[i];
                }
            }
            const double bent = std::sin(2.5 * data[i] * (1.0 + 12.0 * struck) + 4.0 * struck);
            data[i] = 0.35 * bent + 0.6 * past[at];
            past[at] = data[i];
            at = (at + 1) % past.size();
        }
    };

    auto body = vega.NetworkAudioBuffer(0, 512, pipe) | Audio[0];
    attach_quick_process(fold, body);

    auto right = vega.AudioBuffer() | Audio[1];
    attach_quick_process([body](const std::shared_ptr<Buffers::AudioBuffer>& buffer) {
        buffer->get_data() = body->get_data();
    },
        right);

    auto& which = make_persistent(size_t { 0 });
    auto breathe = [pipe, near](double pressure) { pipe->set({ .pressure = near(pressure, 0.05) }); };
    auto pluck = [strings, &which, near](double place) {
        strings[which]->strike(near(place, 0.15), near(0.7, 0.3));
    };

    schedule_pattern(Kriya::recurring(std::vector<size_t> { 2, 0, 3, 3, 1 }),
        [&which](size_t next) { which = next; }, loose({ 0.7, 1.9, 1.1 }), "pitch");
    schedule_pattern(Kriya::recurring(std::vector { 0.33, 0.77, 0.5 }),
        pluck, loose({ 0.5, 0.19, 0.83, 1.3 }), "string");
    schedule_pattern(Kriya::recurring(std::vector { 1900.0, 2650.0, 0.0, 1750.0 }),
        breathe, loose({ 1.7, 0.6, 0.9, 2.4 }), "breath");
    schedule_pattern(Kriya::recurring(std::vector { 0.26, 0.232, 0.292, 0.219 }),
        [pipe](double length) { (void)pipe->set_length(length * get_uniform_random(0.996, 1.004)); },
        loose({ 1.9, 0.8, 2.5 }), "bore", Vruta::ProcessingToken::FRAME_ACCURATE);
}
