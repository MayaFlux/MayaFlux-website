#include "MayaFlux/MayaFlux.hpp"

void settings()
{
}

void compose()
{
    using namespace Nodes::Network;

    auto ring = create_ring(12.0);

    auto pipe = vega.DuctNetwork(0.31, [](double x) { return 0.006 + 0.05 * x; }) | Audio[0];
    (void)pipe->set_mouth_volume(1.3e-6);
    pipe->set({
        .scale = 1.1,
        .pressure = 0.0,
        .resonance = 2200.0,
        .reed_damping = 12000.0,
        .noise = 0.025,
        .reed_area = 1.46e-4,
        .closing_pressure = 3000.0,
        .opening = 2.0e-4,
        .width = 0.008,
    });
    pipe->set_output_mode(OutputMode::AUDIO_COMPUTE);

    auto string = vega.WaveguideNetwork(WaveguideNetwork::WaveguideType::STRING, 103.83) | Audio[0];
    string->set_output_scale(0.6);
    string->set_output_mode(OutputMode::AUDIO_COMPUTE);

    auto source = vega.NetworkAudioBuffer(0, 512, pipe) | Audio[0];
    attach_quick_process([string](const std::shared_ptr<Buffers::AudioBuffer>& buffer) {
        auto& data = buffer->get_data();
        if (const auto block = string->get_node_audio_buffer(0)) {
            for (size_t i = 0; i < data.size() && i < block->size(); ++i) {
                data[i] += (*block)[i];
            }
        }
    },
        source);

    auto right = vega.AudioBuffer() | Audio[1];
    attach_quick_process([source](const std::shared_ptr<Buffers::AudioBuffer>& buffer) {
        buffer->get_data() = source->get_data();
    },
        right);

    make_persistent(record_into(ring, source));

    auto& lag = make_persistent(std::array<double, 3> { 1.1, 3.4, 6.8 });

    auto behind = [&lag](size_t which) {
        return Kinesis::TimeMap { .fn = [&lag, which, now = lag[which]](const double&) mutable {
            now += (lag[which] - now) * 0.015;
            return now;
        } };
    };

    auto& taps = make_persistent(create_tap_set_from_stream(ring)
            .tap()
            .lag(behind(0))
            .level(0.6)
            .on_channels({ 0, 1 })
            .tap()
            .lag(behind(1))
            .level(0.5)
            .on_channels({ 0, 1 })
            .tap()
            .lag(behind(2))
            .level(0.4)
            .on_channels({ 0, 1 })
            .start());

    schedule_pattern(Kriya::recurring(std::vector { 0.14, 0.83, 0.46 }),
        [string, &lag](double place) {
            string->strike(place, get_uniform_random(0.5, 0.9));
            lag[static_cast<size_t>(place * 2.9)] = get_uniform_random(0.2, 9.0);
        },
        { 1.9, 0.7, 2.8 }, "string");
    schedule_pattern(Kriya::recurring(std::vector { 1800.0, 0.0, 2700.0, 0.0 }),
        [pipe](double pressure) { pipe->set({ .pressure = pressure * get_uniform_random(0.96, 1.04) }); },
        { 0.9, 2.3, 0.5, 3.1 }, "breath");
}
