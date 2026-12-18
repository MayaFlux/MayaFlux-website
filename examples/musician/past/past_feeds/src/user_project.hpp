#include "MayaFlux/MayaFlux.hpp"

void settings()
{
}

void compose()
{
    auto ring = create_ring(12.0);

    auto& pitch = make_persistent(std::array<double, 2> { 5.0, 8.0 });

    auto clock_a = vega.Counter(9001);
    auto clock_b = vega.Counter(14009);
    auto clock_c = vega.Counter(56003);

    auto grain_a = vega.Polynomial([&pitch](double x) {
        const double t = x * 9.0;
        return t < 1.0 ? std::sin(3.0 * std::sin(6.283185307 * pitch[0] * t)) * (1.0 - t) * t * 4.0 : 0.0;
    });
    auto grain_b = vega.Polynomial([&pitch](double x) {
        const double t = x * 7.0;
        return t < 1.0 ? std::sin(6.283185307 * pitch[1] * t) * (1.0 - t) * t * 4.0 : 0.0;
    });
    auto gate = vega.Logic(0.5);

    auto grains = std::make_shared<Nodes::CompositeOpNode<3>>(
        std::vector<std::shared_ptr<Nodes::Node>> {
            std::make_shared<Nodes::ChainNode>(clock_a, grain_a),
            std::make_shared<Nodes::ChainNode>(clock_b, grain_b),
            std::make_shared<Nodes::ChainNode>(clock_c, gate) },
        [](std::span<const double> in) {
            return in[2] > 0.5 ? 0.9 * in[0] * in[1] + 0.2 * in[0] : 0.35 * (in[0] + in[1]);
        });

    auto source = vega.NodeBuffer(0, 512, grains) | Audio[0];

    auto& delay = make_persistent(1.7);

    attach_quick_process([ring, &delay](const std::shared_ptr<Buffers::AudioBuffer>& buffer) {
        const uint64_t capacity = ring->get_circular_capacity();
        const auto back = static_cast<uint64_t>(delay * ring->get_sample_rate());
        const uint64_t at = (ring->get_write_head(0) + capacity - back) % capacity;
        auto& data = buffer->get_data();
        const auto past = ring->get_channel_frames(0, at, data.size());
        for (size_t i = 0; i < past.size() && i < data.size(); ++i) {
            data[i] = std::tanh(data[i] + 0.72 * past[i]);
        }
    },
        source);

    auto right = vega.AudioBuffer() | Audio[1];
    attach_quick_process([source](const std::shared_ptr<Buffers::AudioBuffer>& buffer) {
        buffer->get_data() = source->get_data();
    },
        right);

    make_persistent(record_into(ring, source));

    auto& taps = make_persistent(create_tap_set_from_stream(ring)
            .tap()
            .lag(0.45)
            .level(0.6)
            .on_channels({ 0, 1 })
            .tap()
            .lag(Kinesis::TimeMaps::triangle(0.8, 4.0, 0.13, 1.0))
            .level(0.5)
            .on_channels({ 0, 1 })
            .tap()
            .lag(Kinesis::TimeMaps::triangle(2.5, 8.0, 0.31, 5.0))
            .level(0.4)
            .on_channels({ 0, 1 })
            .start());

    gate->on_change([&delay](const auto&) {
        delay = get_uniform_random(0.11, 2.9);
    });
}
