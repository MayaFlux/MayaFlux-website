#include "MayaFlux/MayaFlux.hpp"

void settings()
{
}

void compose()
{
    auto ring = create_ring(16.0);

    auto& pitch = make_persistent(std::array<double, 2> { 19.0, 31.0 });

    auto clock_a = vega.Counter(5003);
    auto clock_b = vega.Counter(9001);
    auto clock_c = vega.Counter(40009);

    auto grain_a = vega.Polynomial([&pitch](double x) {
        const double t = x * 9.0;
        return t < 1.0 ? std::sin(6.283185307 * pitch[0] * t) * std::pow(std::sin(3.14159265 * t), 4.0) : 0.0;
    });
    auto grain_b = vega.Polynomial([&pitch](double x) {
        const double t = x * 7.0;
        return t < 1.0 ? std::sin(6.283185307 * pitch[1] * t) * std::pow(std::sin(3.14159265 * t), 2.0) : 0.0;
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

    constexpr size_t layers = 16;
    auto& place = make_persistent(std::array<double, layers> {});
    auto builder = create_tap_set_from_stream(ring);

    for (size_t i = 0; i < layers; ++i) {
        const double ratio = 0.25 * static_cast<double>(2 + i % 7) * get_uniform_random(0.995, 1.005);
        const double base = get_uniform_random(0.4, 5.0);
        const double window = get_uniform_random(1.5, 6.0);

        builder.tap()
            .lag(Kinesis::TimeMap { .fn = [&place, i, ratio, base, window](const double& t) {
                const double travelled = std::fmod((1.0 - ratio) * t, window);
                const double within = travelled < 0.0 ? travelled + window : travelled;
                place[i] = within / window;
                return base + within;
            } })
            .level(0.0)
            .on_channels({ 0, 1 });
    }

    auto& cloud = make_persistent(builder.start());

    schedule_metro(0.02, [&cloud, &place]() {
        for (size_t i = 0; i < layers; ++i) {
            const double fade = std::sin(std::numbers::pi * place[i]);
            cloud.level(i, 0.3 * fade * fade);
        }
    },
        "fade");
}
