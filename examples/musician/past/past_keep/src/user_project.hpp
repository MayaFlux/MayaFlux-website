#include "MayaFlux/MayaFlux.hpp"

void settings()
{
}

void compose()
{
    auto ring = create_ring(12.0);

    auto& pitch = make_persistent(std::array<double, 2> { 7.0, 16.0 });

    auto clock_a = vega.Counter(8009);
    auto clock_b = vega.Counter(10007);
    auto clock_c = vega.Counter(36007);

    auto grain_a = vega.Polynomial([&pitch](double x) {
        const double t = x * 4.0;
        return t < 1.0 ? std::sin(6.283185307 * pitch[0] * t) * std::exp(-2.5 * t) : 0.0;
    });
    auto grain_b = vega.Polynomial([&pitch](double x) {
        const double t = x * 3.0;
        return t < 1.0 ? std::sin(6.283185307 * pitch[1] * t * t) * std::exp(-2.0 * t) : 0.0;
    });
    auto gate = vega.Logic(0.5);

    auto grains = std::make_shared<Nodes::CompositeOpNode<3>>(
        std::vector<std::shared_ptr<Nodes::Node>> {
            std::make_shared<Nodes::ChainNode>(clock_a, grain_a),
            std::make_shared<Nodes::ChainNode>(clock_b, grain_b),
            std::make_shared<Nodes::ChainNode>(clock_c, gate) },
        [](std::span<const double> in) {
            return in[2] > 0.5 ? 1.8 * in[0] * in[1] + 0.4 * in[0] : 1.4 * (in[0] + in[1]);
        });

    auto source = vega.NodeBuffer(0, 512, grains) | Audio[0];
    auto right = vega.AudioBuffer() | Audio[1];
    attach_quick_process([source](const std::shared_ptr<Buffers::AudioBuffer>& buffer) {
        buffer->get_data() = source->get_data();
    },
        right);

    make_persistent(record_into(ring, source));

    auto& taps = make_persistent(create_tap_set_from_stream(ring)
            .tap()
            .lag(0.9)
            .level(0.6)
            .on_channels({ 0, 1 })
            .tap()
            .lag(Kinesis::TimeMaps::triangle(0.6, 2.5, 0.17, 2.0))
            .level(0.5)
            .on_channels({ 0, 1 })
            .tap()
            .lag(Kinesis::TimeMaps::triangle(2.0, 6.0, 0.29, 3.0))
            .level(0.4)
            .on_channels({ 0, 1 })
            .start());

    auto& kept = make_persistent(std::deque<Kriya::TapSet> {});

    schedule_metro(6.5, [ring, &kept]() {
        auto held = ring->snapshot(static_cast<uint64_t>(2.0 * ring->get_sample_rate()));
        if (!held) {
            return;
        }
        if (kept.size() == 3) {
            kept.front().stop();
            kept.pop_front();
        }
        kept.push_back(create_tap_set_from_stream(held)
                .tap()
                .speed(get_uniform_random(0.24, 0.27))
                .level(0.45)
                .on_channels({ 0, 1 })
                .tap()
                .speed(get_uniform_random(0.49, 0.52))
                .backward()
                .level(0.3)
                .on_channels({ 0, 1 })
                .start());
    },
        "keep", Vruta::ProcessingToken::FRAME_ACCURATE);
}
