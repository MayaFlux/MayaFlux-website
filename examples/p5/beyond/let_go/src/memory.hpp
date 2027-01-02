#pragma once

#include "world.hpp"

// Memory keeps what the ground is told to keep, and gives it back late.

using Field = std::vector<float>;

/** @brief One number for each cell of air that lies on the ground, from all the grains under it. */
inline std::shared_ptr<Field> kept(World& world, const std::vector<uint8_t>& bytes)
{
    std::vector<glm::vec4> grains(bytes.size() / sizeof(glm::vec4));
    std::memcpy(grains.data(), bytes.data(), bytes.size());

    auto field = std::make_shared<Field>(made.floor);
    const size_t wide = made.side / made.air.x;
    float alive = 0.0F;
    for (size_t i = 0; i < grains.size(); ++i) {
        const size_t row = i / made.side / wide;
        const size_t column = i % made.side / wide;
        alive += grains[i].x;
        (*field)[row * made.air.x + column] += grains[i].w / (wide * wide);
    }
    world.alive = alive / grains.size();
    return field;
}

/** @brief Four times a second the ground is asked. A reflow follows far behind the answers. */
inline auto make_memory(World& world, const std::shared_ptr<Nexus::Fabric>& fabric,
    const std::shared_ptr<Buffers::RelaxationGridBuffer>& ground)
{
    auto ring = Kakshya::FrameRing<Field>::create(160);
    const auto late = Kinesis::constant<double, double>(made.behind);
    auto gives_back = [&world](
                          const std::shared_ptr<const Field>& was, const Kriya::FrameContext&) {
        world.remembered = *was;
    };
    auto memory = Kriya::ReflowBuilder<Field>::sampling(ring, gives_back, 0.0, get_scheduler())
                      .route({ .selector = Kriya::trailing_frames(ring, late) })
                      .start();

    const auto nothing = [](const Nexus::InfluenceContext&) {};
    fabric->wire(store(std::make_shared<Nexus::Emitter>(nothing)))
        .on(ground->snapshot_source(), [&world, ring](const std::vector<uint8_t>& bytes) {
            ring->append(kept(world, bytes), world.now);
        })
        .finalise();
    schedule_metro(0.25, [ground] { ground->request_snapshot(); }, "ask");
    return memory;
}
