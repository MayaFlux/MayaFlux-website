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

    auto pipe = vega.DuctNetwork(0.25, [](double x) { return 0.006 + 0.05 * x; }) | Audio[{ 0, 1 }];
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
    for (const double pitch : { 103.83, 123.47, 155.56, 207.65 }) {
        auto string = vega.WaveguideNetwork(WaveguideNetwork::WaveguideType::STRING, near(pitch, 0.006)) | Audio[{ 0, 1 }];
        string->set_output_scale(0.68);
        strings.push_back(string);
    }

    auto& fabric = make_persistent(create_fabric("nexus"));
    auto& age = make_persistent(0.0);

    for (const double rate : { 0.67, 1.81 }) {
        auto walker = std::make_shared<Nexus::Emitter>([](const Nexus::InfluenceContext&) { });
        fabric->wire(walker)
            .every(1.0 / 60.0)
            .position_from([&age, pace = near(rate, 0.05), t = 0.0]() mutable {
                t += 1.0 / 60.0;
                age = std::max(age, t);
                const double reach = std::min(1.0, 0.2 + t / 35.0);
                return glm::vec3(reach * std::sin(pace * t), reach * std::sin(1.43 * pace * t), 0.0);
            })
            .finalise();
    }

    const std::array<glm::vec3, 4> places { { { -0.6F, -0.6F, 0.0F }, { 0.6F, -0.6F, 0.0F }, { -0.6F, 0.6F, 0.0F }, { 0.6F, 0.6F, 0.0F } } };
    for (size_t i = 0; i < places.size(); ++i) {
        fabric->add_expanse(std::make_shared<Nexus::Expanse>(
            [at = places[i]](const glm::vec3& p) { return glm::distance(p, at) < 0.45F; },
            [string = strings[i], &age, near](uint32_t) { string->strike(near(0.15 + std::fmod(age, 0.7), 0.1), near(0.8, 0.2)); },
            [](uint32_t) { }));
    }

    fabric->add_expanse(std::make_shared<Nexus::Expanse>(
        [](const glm::vec3& p) { return glm::length(p) < 0.3F; },
        [pipe, &age, near](uint32_t) { pipe->set({ .pressure = near(1700.0 + 900.0 * std::fmod(age, 1.0), 0.04) }); },
        [pipe](uint32_t) { pipe->set({ .pressure = 0.0 }); }));

    fabric->commit_every(1.0 / 60.0, Vruta::ProcessingToken::SAMPLE_ACCURATE);
    schedule_pattern(Kriya::recurring(std::vector { 0.25, 0.223, 0.281 }),
        [pipe](double length) { (void)pipe->set_length(length * get_uniform_random(0.996, 1.004)); },
        loose({ 2.6, 1.4, 3.3 }), "bore", Vruta::ProcessingToken::FRAME_ACCURATE);
}
