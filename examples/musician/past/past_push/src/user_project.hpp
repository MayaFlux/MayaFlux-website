#include "MayaFlux/MayaFlux.hpp"

void settings()
{
}

void compose()
{
    auto ring = create_ring(12.0);

    auto& pitch = make_persistent(std::array<double, 2> { 11.0, 6.0 });

    auto clock_a = vega.Counter(6007);
    auto clock_b = vega.Counter(13001);
    auto clock_c = vega.Counter(44017);

    auto grain_a = vega.Polynomial([&pitch](double x) {
        const double t = x * 9.0;
        return t < 1.0 ? std::sin(6.283185307 * pitch[0] * t + 2.5 * std::sin(12.56637061 * pitch[0] * t)) * (1.0 - t) * (1.0 - t) : 0.0;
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

    auto& lag = make_persistent(std::array<double, 3> { 0.5, 2.2, 7.3 });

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

    gate->on_change_to(true, [&lag](const auto&) {
        lag = { get_uniform_random(0.08, 0.6), get_uniform_random(0.8, 3.0), get_uniform_random(3.5, 9.0) };
    });
    gate->on_change_to(false, [&lag](const auto&) {
        std::swap(lag[0], lag[2]);
    });
}
