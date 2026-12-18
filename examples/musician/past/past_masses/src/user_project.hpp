#include "MayaFlux/MayaFlux.hpp"

void settings()
{
}

void compose()
{
    struct Stream {
        double period, squeeze, cycles;
    };

    auto ring = create_ring(12.0);
    auto& streams = make_persistent(std::array<Stream, 12> {});
    auto& age = make_persistent(0.0);

    constexpr std::array<uint32_t, 12> apart { 7001, 11003, 13001, 17011, 19001, 23003, 29009, 31013, 37003, 41011, 43003, 47017 };
    std::array<std::shared_ptr<Nodes::Generator::Counter>, 12> clocks;
    std::array<std::shared_ptr<Nodes::Node>, 12> grains;

    for (size_t i = 0; i < streams.size(); ++i) {
        streams[i] = { static_cast<double>(apart[i]), 9.0, get_uniform_random(6.0, 22.0) };
        clocks[i] = vega.Counter(apart[i]);
        grains[i] = std::make_shared<Nodes::ChainNode>(clocks[i], vega.Polynomial([&streams, i](double x) {
            const double t = x * streams[i].squeeze;
            const double swell = std::sin(3.14159265 * t);
            return t < 1.0 ? std::sin(6.283185307 * streams[i].cycles * t) * swell * swell : 0.0;
        }));
    }

    auto side = [&grains](uint32_t channel) {
        std::vector<std::shared_ptr<Nodes::Node>> mine;
        for (size_t i = channel; i < grains.size(); i += 2) {
            mine.push_back(grains[i]);
        }
        auto sum = std::make_shared<Nodes::CompositeOpNode<6>>(mine, [](std::span<const double> in) {
            return 0.17 * std::accumulate(in.begin(), in.end(), 0.0);
        });
        return vega.NodeBuffer(channel, 512, sum) | Audio[channel];
    };
    auto left = side(0);
    side(1);

    make_persistent(record_into(ring, left));
    make_persistent(create_tap_set_from_stream(ring)
            .tap()
            .lag(Kinesis::TimeMaps::triangle(0.5, 6.0, 0.19, 0.5))
            .level(0.35)
            .on_channels({ 1 })
            .tap()
            .lag(Kinesis::TimeMaps::triangle(2.0, 9.0, 0.11, 7.0))
            .level(0.3)
            .on_channels({ 0 })
            .start());

    schedule_metro(0.05, [&streams, &age, clocks, apart]() {
        age += 0.05;
        for (size_t i = 0; i < streams.size(); ++i) {
            const auto k = static_cast<double>(i);
            Stream want { static_cast<double>(apart[i]), 9.0, streams[i].cycles };
            if (age > 12.0 && age <= 30.0) {
                want = { 397.0 + 6.0 * k, 1.0, 3.0 };
            } else if (age > 30.0) {
                const std::array<Stream, 3> families { { { 61001.0 + 2003.0 * k, 1.2, 90.0 + 7.0 * k },
                    { 1201.0 + 97.0 * k, 11.0, 2.0 },
                    { 8009.0 + 501.0 * k, 2.5, 38.0 + 3.0 * k } } };
                want = families[(i / 2) % 3];
            }
            const double pull = 0.025;
            streams[i].period += (want.period - streams[i].period) * pull;
            streams[i].squeeze += (want.squeeze - streams[i].squeeze) * pull;
            streams[i].cycles += (want.cycles - streams[i].cycles) * pull;
            clocks[i]->set_modulo(static_cast<uint32_t>(streams[i].period));
        }
    },
        "shape");
}
