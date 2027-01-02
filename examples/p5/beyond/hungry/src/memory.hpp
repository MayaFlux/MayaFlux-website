#pragma once

#include "hungry.hpp"

// Memory keeps what the ground is told to keep, and gives it back late.

using Field = std::vector<float>;

/** @brief One number for each cell of air that lies on the ground, from all the grains under it. */
inline std::shared_ptr<Field> kept(World& world, Herd& all, const std::vector<uint8_t>& bytes)
{
    std::vector<glm::vec4> grains(bytes.size() / sizeof(glm::vec4));
    std::memcpy(grains.data(), bytes.data(), bytes.size());

    auto field = std::make_shared<Field>(made.floor);
    const size_t wide = made.side / made.air.x;
    Field lives(made.floor);
    Field ripe(made.floor);
    float alive = 0.0F;
    for (size_t i = 0; i < grains.size(); ++i) {
        const size_t row = i / made.side / wide;
        const size_t column = i % made.side / wide;
        alive += grains[i].x;
        const size_t cell = row * made.air.x + column;
        (*field)[cell] += grains[i].w / (wide * wide);
        lives[cell] += grains[i].x / (wide * wide);
        ripe[cell] += grains[i].z / (wide * wide);
    }
    world.alive = alive / grains.size();
    all.lives = std::move(lives);
    all.ripe = std::move(ripe);
    return field;
}

/** @brief Every eighth picture the ground is asked. A reflow follows far behind the answers. */
inline auto make_memory(World& world, Herd& all, const std::shared_ptr<Nexus::Fabric>& fabric,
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
        .on(ground->snapshot_source(), [&world, &all, ring](const std::vector<uint8_t>& bytes) {
            ring->append(kept(world, all, bytes), world.now);
        })
        .finalise();
    world.ask = [ground] { ground->request_snapshot(); };
    return memory;
}
