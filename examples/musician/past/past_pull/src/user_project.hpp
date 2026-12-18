#include "MayaFlux/MayaFlux.hpp"

void settings()
{
}

void compose()
{
    auto ring = create_ring(12.0);

    auto& pitch = make_persistent(std::array<double, 2> { 9.0, 14.0 });
    auto& lag = make_persistent(std::array<double, 3> { 0.7, 2.9, 6.1 });

    auto clock_a = vega.Counter(7919);
    auto clock_b = vega.Counter(12007);
    auto clock_c = vega.Counter(52009);

    auto grain_a = vega.Polynomial([&pitch](double x) {
        const double t = x * 9.0;
        return t < 1.0 ? std::sin(6.283185307 * pitch[0] * t) * (1.0 - t) * (1.0 - t) : 0.0;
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
    auto right = vega.AudioBuffer() | Audio[1];
    attach_quick_process([source](const std::shared_ptr<Buffers::AudioBuffer>& buffer) {
        buffer->get_data() = source->get_data();
    },
        right);

    make_persistent(record_into(ring, source));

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

    auto heard = [ring, &taps](size_t tap) {
        const auto at = taps.position(tap);
        if (!at) {
            return 0.0;
        }
        const auto frames = ring->get_channel_frames(0, *at, 256);
        double sum = 0.0;
        for (const double s : frames) {
            sum += std::abs(s);
        }
        return frames.empty() ? 0.0 : sum / static_cast<double>(frames.size());
    };

    clock_a->on_wrap([&pitch, heard](const auto&) {
        pitch[0] = 5.0 + 160.0 * heard(1);
    });
    clock_b->on_wrap([&pitch, heard](const auto&) {
        pitch[1] = 7.0 + 240.0 * heard(2);
    });

    gate->on_change_to(true, [&lag](const auto&) {
        lag = { get_uniform_random(0.1, 0.5), get_uniform_random(1.0, 4.0), get_uniform_random(4.0, 10.0) };
    });
    gate->on_change_to(false, [&lag](const auto&) {
        std::swap(lag[0], lag[2]);
    });
}
