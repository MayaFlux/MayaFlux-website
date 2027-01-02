#pragma once

#include "world.hpp"
#include "MayaFlux/Buffers/Staging/DataReadProcessor.hpp"

// The hungry: heaps that go over the land and eat. Each is a Presence in the Nexus, and feels the
// others.

constexpr struct {
    size_t most = 24; ///< there is never room for more
    size_t first = 7;
    uint32_t grains = 120000; ///< what one of them is made of
    float apart = 0.46F; ///< how far off they feel each other
    float starves = 0.015F; ///< what it uses up in a second
    float grazes = 0.13F; ///< what it takes from living ground
    float swallows = 0.00005F; ///< what one seed gives it
} herd;

/** @brief One of them. */
struct Heap {
    std::shared_ptr<Nexus::Presence> here;
    glm::vec2 at { 0.0F };
    glm::vec2 goes { 0.0F };
    glm::vec2 pushed { 0.0F }; ///< away from those who are too near
    float full = 0.0F; ///< at nothing it dies, and at more than enough there are two
    float rolled = 0.0F;
    float dying = 0.0F; ///< from 1 down to 0, while it falls apart
    float turns = 0.0F;
    uint32_t ate = 0; ///< seeds, since the beginning
    [[nodiscard]] bool lives() const { return full > 0.0F; }
    [[nodiscard]] float size() const { return 0.050F + 0.060F * std::min(full, 1.3F); }
};

/** @brief All of them, and what they know of the land. */
struct Herd {
    std::vector<Heap> heaps = std::vector<Heap>(herd.most);
    std::vector<float> lives = std::vector<float>(made.floor); ///< what is alive, seen from above
    std::vector<float> ripe = std::vector<float>(made.floor);
    std::vector<float> warm = std::vector<float>(made.floor);
    std::vector<glm::vec4> told = std::vector<glm::vec4>(2 * herd.most); ///< for the shaders

    /** @brief How much of something there is at a place. */
    [[nodiscard]] float at(const std::vector<float>& field, glm::vec2 p) const
    {
        const auto c = glm::clamp((p * 0.5F + 0.5F) * float(made.air.x), 0.0F, made.air.x - 1.0F);
        return field[size_t(c.y) * made.air.x + size_t(c.x)];
    }

    /** @brief What draws it on, from whoever is tied to it. */
    [[nodiscard]] float smell(const World& world, glm::vec2 p) const
    {
        return 1.6F * world.is(Land, Hungry) * at(lives, p)
            + 2.2F * world.is(Swarm, Hungry) * at(ripe, p)
            + 0.5F * world.is(Air, Hungry) * std::min(at(warm, p), 1.0F)
            + 1.6F * world.is(Past, Hungry) * at(world.remembered, p);
    }

    void begin()
    {
        for (size_t n = 0; n < herd.first; ++n)
            born(heaps[n], { get_uniform_random(-0.85, 0.85), get_uniform_random(-0.85, 0.85) }, 0.75F);
    }

    void born(Heap& heap, glm::vec2 where, float full)
    {
        heap.at = where;
        heap.full = full;
        heap.dying = 0.0F;
        heap.turns = get_uniform_random(0.0, 6.28);
    }

    /** @brief What the card says: how many seeds each has swallowed, and where it is warm. */
    void learn(const World& world, const Kakshya::DataVariant& read)
    {
        const auto* bytes = std::get_if<std::vector<uint8_t>>(&read);
        if (!bytes || world.now < 0.5F)
            return;
        const size_t flies = made.lands + made.air.x * made.air.y * made.air.z;
        std::memcpy(warm.data(), bytes->data() + flies * sizeof(float), made.floor * sizeof(float));
        std::vector<uint32_t> ate(herd.most);
        const size_t eaten = (flies + 2 * made.floor) * sizeof(uint32_t);
        std::memcpy(ate.data(), bytes->data() + eaten, herd.most * sizeof(uint32_t));
        for (size_t n = 0; n < heaps.size(); ++n) {
            if (heaps[n].lives())
                heaps[n].full += herd.swallows * (ate[n] - heaps[n].ate);
            heaps[n].ate = ate[n];
        }
    }

    void go_on(const World& world, float seconds)
    {
        for (auto& heap : heaps) {
            heap.dying = std::max(heap.dying - seconds / 6.0F, 0.0F);
            if (heap.lives())
                live(world, heap, seconds);
            place(heap);
        }
        for (size_t n = 0; n < heaps.size(); ++n) {
            const auto& heap = heaps[n];
            const float there = heap.lives() ? heap.size() : heap.dying > 0.0F ? 0.065F : 0.0F;
            told[2 * n] = { heap.at, there, heap.lives() ? std::min(heap.full, 1.3F) : -heap.dying };
            told[2 * n + 1] = { heap.goes, heap.rolled, 0.0F };
        }
    }

private:
    void live(const World& world, Heap& heap, float seconds)
    {
        // It smells its way, near and far. Where there is nothing it wanders.
        glm::vec2 drawn { 0.0F };
        for (int n = 0; n < 12; ++n) {
            const float a = 0.5236F * n + heap.turns;
            const glm::vec2 way { std::cos(a), std::sin(a) };
            for (const float far : { 0.08F, 0.20F, 0.45F })
                drawn += way * smell(world, heap.at + way * far) / (0.4F + 3.0F * far);
        }
        heap.turns += get_uniform_random(-1.0, 1.0) * 2.0F * seconds;
        const float strong = glm::length(drawn);
        const glm::vec2 wanders { std::cos(heap.turns), std::sin(heap.turns) };
        auto wants = strong > 0.02F ? drawn / strong : wanders * 0.55F;
        const float edge = glm::smoothstep(0.80F, 0.98F, glm::length(heap.at));
        wants += heap.pushed * 1.6F - heap.at * 2.0F * edge;
        heap.pushed = glm::vec2(0.0F);

        // It slows down where it finds something, and it never turns quickly.
        const float finds = std::min(1.5F * smell(world, heap.at), 1.0F);
        const float pace = glm::mix(0.095F, 0.032F, finds);
        heap.goes = glm::mix(heap.goes, wants * pace, Kinesis::damp(0.0F, 1.0F, 1.0F / 0.9F, seconds));
        heap.at = glm::clamp(heap.at + heap.goes * seconds, -0.94F, 0.94F);
        heap.rolled += glm::length(heap.goes) * seconds / heap.size();

        heap.full -= herd.starves * seconds;
        heap.full += herd.grazes * world.is(Land, Hungry) * at(lives, heap.at) * seconds;
        if (heap.full <= 0.0F) {
            heap.full = 0.0F;
            heap.dying = 1.0F;
        } else if (heap.full > 1.25F) {
            const auto room = std::ranges::find_if(
                heaps, [](const Heap& other) { return !other.lives() && other.dying == 0.0F; });
            if (room != heaps.end()) {
                heap.full = 0.62F;
                born(*room, heap.at + 0.09F * glm::vec2(-heap.goes.y, heap.goes.x) / pace, 0.62F);
            }
        }
    }

    void place(Heap& heap) const
    {
        Nexus::PlacementControls stands { .position = Nexus::Quantity::unset(), .orientation = {} };
        if (heap.lives())
            stands.position = glm::vec3(heap.at.x, 0.0F, heap.at.y);
        heap.here->set(stands);
    }
};

/** @brief Lets them in: who they are to each other, what they are told, and how they are seen. */
inline auto make_hungry(World& world, Herd& all, const std::shared_ptr<Nexus::Fabric>& fabric,
    const std::shared_ptr<Buffers::VKBuffer>& between, Portal::Graphics::RenderConfig where)
{
    for (auto& heap : all.heaps) {
        heap.here = make_persistent_shared<Nexus::Presence>(
            herd.apart, [](const Nexus::PerceptionContext&) {}, [](const Nexus::InfluenceContext&) {},
            [&all, &heap](uint32_t id, float weight) {
                for (const auto& other : all.heaps)
                    if (&other != &heap && other.here->id() == id && other.at != heap.at)
                        heap.pushed += glm::normalize(heap.at - other.at) * weight;
            });
        fabric->wire(heap.here).finalise();
    }
    all.begin();

    // What each has eaten, and where the air is warm, comes back from the card.
    auto reader = std::make_shared<Buffers::DataReadProcessor>();
    reader->set_skip_while_pending(true);
    add_processor(reader, between, Buffers::ProcessingToken::GRAPHICS_BACKEND);
    world.before.emplace_back([&world, &all, reader](float seconds) {
        if (reader->has_result()) {
            if (const auto read = reader->resolve_bytes())
                all.learn(world, *read);
        }
        if (!reader->is_pending())
            reader->read_bytes();
        all.go_on(world, seconds); });

    where.vertex_shader = "heap.vert.spv";
    where.fragment_shader = "grain.frag.spv";
    const auto one = vega.PointCollectionNode(std::vector<PointVertex>(1));
    auto heaps = vega.GeometryBuffer(one) | Graphics;
    heaps->setup_rendering(where);
    auto draw = heaps->get_render_processor();
    draw->set_vertex_range(0, herd.most * herd.grains);
    draw->add_binding("hungry", { 1, 1 });
    draw->feed("hungry", [&all] { return Kakshya::DataVariant(all.told); });
    show(world, draw);
    return heaps;
}
