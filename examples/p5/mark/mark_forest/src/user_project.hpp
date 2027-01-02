#pragma once

#include "MayaFlux/MayaFlux.hpp"
#include "MayaFlux/SimulationIncludes.hpp"
#include "MayaFlux/Kakshya/Utils/SurfaceUtils.hpp"
#include <complex>
#include "hand.hpp"

// One mark, and it grows. Draw another with the left button.

constexpr struct {
    uint32_t across = 1280;
    uint32_t down = 2560;
    uint32_t a_second = 30;
    float angle = 0.95F;
    glm::vec3 mist { 0.70F, 0.745F, 0.69F };
} drops;

/** @brief Stands the stroke on the ground, with its first half upright. While you draw, it stays under your hand. */
inline void plant(std::vector<glm::vec4>& state, bool drawing)
{
    const auto line = std::span(state).subspan(made.many, made.steps);
    const float reach = 3.3F * std::tan(drops.angle * 0.5F); // half of what you see where it stands
    const glm::vec2 root = line.front();
    const auto up = glm::vec2(line[made.steps * 2 / 5]) - root;
    const float lean = drawing ? 0.0F : std::atan2(up.x, up.y);
    for (auto& m : line) {
        if (drawing) {
            m = glm::vec4(glm::vec2(m.x, m.y) * reach + glm::vec2(0.0F, 1.2F), m.z * reach, 0.0F) / 2.5F;
            continue;
        }
        const auto p = glm::vec2(m) - root;
        m.x = p.x * std::cos(lean) - p.y * std::sin(lean);
        m.y = p.x * std::sin(lean) + p.y * std::cos(lean);
    }
}

struct Walk {
    float now = 0.0F;
    glm::vec3 eye { 0.0F, 1.2F, 3.3F };
    glm::vec3 sees { 0.0F, 1.2F, 0.0F };

    void begin(bool made_one) { now = made_one ? 2.7F : 0.0F; }

    void go_on(float seconds)
    {
        now += seconds;
        const auto path = [](float z) { return 1.0F + 0.55F * std::sin(z * 0.45F) + 0.2F * std::sin(z * 1.1F); };
        const float in = glm::smoothstep(8.5F, 15.0F, now);
        const float z = 3.3F - 0.42F * std::max(now - 10.0F, 0.0F) * in;
        const float up = glm::smoothstep(25.0F, 33.0F, now);
        eye = glm::mix(glm::vec3(0.0F, 1.2F, 3.3F), glm::vec3(path(z), 0.95F, z), in);
        const auto on = glm::vec3(path(z - 1.6F), 1.05F + 1.9F * up, z - 1.6F);
        sees = glm::mix(glm::vec3(0.0F, 1.2F, 0.0F), on, in);
    }

    [[nodiscard]] Kinesis::ViewTransform view(const std::shared_ptr<Core::Window>& window) const
    {
        return Kinesis::look_at_perspective(eye, sees, drops.angle, aspect_ratio(window), 0.02F, 60.0F);
    }
};

void settings()
{
    Config::get_global_graphics_config().target_frame_rate = drops.a_second;
}

void compose()
{
    using Grid = Buffers::RelaxationGridBuffer::GridConfig;
    using Kakshya::GpuValue;

    auto window = create_window({ .title = "One mark: a forest", .width = 1600, .height = 900,
        .clear_color = { drops.mist.r, drops.mist.g, drops.mist.b, 1.0F } });
    window->show();

    auto trees = vega.evolve(
        Grid {
            .width = drops.across,
            .height = drops.down,
            .rule = { .state = Kakshya::GpuDataFormat::VEC4_F32, .shader = "keep.comp.spv" },
            .emit = { .state = Kakshya::GpuDataFormat::VEC4_F32, .shader = "forest.comp.spv",
                .constants = std::vector<Grid::Constant>(14, 0.0F) },
        },
        [](uint32_t, uint32_t) { return glm::vec4(0.0F); }, { .target_window = window });

    auto& hand = make_persistent<Hand>();
    auto& walk = make_persistent<Walk>();
    auto& state = make_persistent<std::vector<glm::vec4>>(drops.across * drops.down);

    schedule_metro(1.0 / 60.0, [&hand, &state, trees] {
        hand.go_on(1.0F / drops.a_second);
        if (!hand.fresh)
            return;
        const bool drawing = hand.down;
        hand.tell(state);
        plant(state, drawing);
        trees->seed_state(state.data(), state.size() * sizeof(glm::vec4)); }, "hand", Vruta::ProcessingToken::FRAME_ACCURATE);

    listen(hand, window, [&walk](bool made_one) { walk.begin(made_one); });
    auto look = trees->emit_processor();
    look->feed("now", [&walk, &hand] {
        if (!hand.down)
            walk.go_on(1.0F / drops.a_second);
        return hand.down ? 2.4F : hand.yours ? std::max(walk.now, 2.4F) : walk.now; }, 8);
    look->feed("down", [window] { return double(Kakshya::query_surface_extent(window).second); }, 12);
    look->feed("mist", [] { return GpuValue { glm::vec4(drops.mist, 1.0F) }; }, 16);
    look->feed("eye", [&walk, window] { return GpuValue { glm::vec4(walk.eye, aspect_ratio(window)) }; }, 32);
    look->feed("ahead", [&walk] {
        return GpuValue { glm::vec4(glm::normalize(walk.sees - walk.eye), std::tan(drops.angle * 0.5F)) }; }, 48);

    trees->get_render_processor()->set_view_transform_source(
        [&walk, window] { return walk.view(window); }, true, Portal::Graphics::CullMode::NONE);
}
