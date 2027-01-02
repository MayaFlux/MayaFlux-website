#pragma once

#include "MayaFlux/MayaFlux.hpp"
#include "MayaFlux/SimulationIncludes.hpp"
#include "MayaFlux/Kakshya/Utils/SurfaceUtils.hpp"
#include <complex>
#include "hand.hpp"

// One mark, and they only sit on it. Pass over them quickly. Draw another with the left button.

constexpr struct {
    uint32_t across = 1280;
    uint32_t down = 2048;
    uint32_t a_second = 30;
    float size = 1.75F; ///< how large the mark is when they are all at home
    float angle = 0.95F; ///< how wide you see
} drops;

/** @brief Where you stand, and how quickly your hand goes. */
struct Watch {
    float now = 0.0F;
    float in = 0.0F; ///< how far you have gone among them
    float quick = 0.0F;
    glm::vec2 before { 0.0F };

    void go_on(const Hand& hand, float seconds)
    {
        now += seconds;
        quick = std::lerp(quick, hand.down ? 0.0F : glm::distance(hand.at, before) / seconds, 0.6F);
        before = hand.at;
    }

    void begin(bool made_one) { now = made_one ? 2.7F : 0.0F; }
    void walk(float steps) { in = std::clamp(in + steps, 0.0F, 1.0F); }

    [[nodiscard]] glm::vec3 eye() const
    {
        return { 0.25F * std::sin(now * 0.2F) * in, 0.1F * in, glm::mix(3.3F, 1.0F, in) };
    }

    [[nodiscard]] glm::vec3 ahead() const
    {
        return glm::normalize(glm::vec3(0.0F, 0.12F * in, -1.5F) - eye());
    }

    /** @brief Which way the pointer points, and how quick it is. */
    [[nodiscard]] glm::vec4 points(const Hand& hand) const
    {
        const auto right = glm::normalize(glm::cross(ahead(), glm::vec3(0.0F, 1.0F, 0.0F)));
        const auto over = glm::cross(right, ahead());
        const auto aside = right * hand.at.x + over * hand.at.y;
        return { glm::normalize(ahead() + std::tan(drops.angle * 0.5F) * aside), quick };
    }

    /** @brief Where the line is. While you draw, it stays under your hand. */
    [[nodiscard]] glm::vec4 whole(const Hand& hand) const
    {
        const float reach = 3.3F * std::tan(drops.angle * 0.5F);
        if (hand.down)
            return { 0.0F, 0.0F, reach, 0.0F };
        const float settled = hand.yours ? glm::smoothstep(2.7F, 3.9F, now) : 1.0F;
        const float size = glm::mix(hand.stroke.drawn_size, drops.size, settled);
        return { hand.stroke.drawn_at * reach * (1.0F - settled), size * reach, 0.0F };
    }

    [[nodiscard]] Kinesis::ViewTransform view(const std::shared_ptr<Core::Window>& window) const
    {
        return Kinesis::look_at_perspective(
            eye(), eye() + ahead(), drops.angle, aspect_ratio(window), 0.02F, 60.0F);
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

    auto window = create_window({ .title = "One mark: a flock", .width = 1600, .height = 900 });
    window->show();

    auto flock = vega.evolve(
        Grid {
            .width = drops.across,
            .height = drops.down,
            .rule = { .state = Kakshya::GpuDataFormat::VEC4_F32, .shader = "flock.comp.spv",
                .constants = std::vector<Grid::Constant>(14, 0.0F) },
            .emit = { .state = Kakshya::GpuDataFormat::VEC4_F32, .shader = "dusk.comp.spv",
                .constants = std::vector<Grid::Constant>(16, 0.0F) },
        },
        [](uint32_t, uint32_t) { return glm::vec4(0.0F); }, { .target_window = window });

    auto& hand = make_persistent<Hand>();
    auto& watch = make_persistent<Watch>();
    auto& state = make_persistent<std::vector<glm::vec4>>(drops.across * drops.down);

    schedule_metro(1.0 / 60.0, [&hand, &state, flock] {
        hand.go_on(1.0F / drops.a_second);
        if (!hand.fresh)
            return;
        hand.tell(state);
        flock->seed_state(state.data(), state.size() * sizeof(glm::vec4)); },
        "hand", Vruta::ProcessingToken::FRAME_ACCURATE);

    auto rule = flock->step_processor();
    rule->feed("clock", [&watch, &hand] {
        const float passed = 1.0F / drops.a_second;
        watch.go_on(hand, passed);
        return GpuValue { glm::vec2(watch.now, passed) }; }, 8);
    rule->feed("points", [&watch, &hand] { return GpuValue { watch.points(hand) }; }, 16);
    rule->feed("eye", [&watch] { return GpuValue { glm::vec4(watch.eye(), 0.0F) }; }, 32);
    rule->feed("whole", [&watch, &hand] { return GpuValue { watch.whole(hand) }; }, 48);

    auto look = flock->emit_processor();
    look->feed("now", [&watch] { return watch.now; }, 8);
    look->feed("down", [window] {
        return double(Kakshya::query_surface_extent(window).second); }, 12);
    look->feed("eye", [&watch, window] {
        return GpuValue { glm::vec4(watch.eye(), aspect_ratio(window)) }; }, 16);
    look->feed("ahead", [&watch] {
        return GpuValue { glm::vec4(watch.ahead(), std::tan(drops.angle * 0.5F)) }; }, 32);
    look->feed("whole", [&watch, &hand] { return GpuValue { watch.whole(hand) }; }, 48);
    look->feed("written", [&watch, &hand] {
        return hand.down || hand.yours ? 1.0F : glm::smoothstep(0.6F, 2.6F, watch.now); }, 64);
    look->feed("chosen", [&hand] { return float(hand.mark.chosen) * 20.0F; }, 68);

    flock->get_render_processor()->set_view_transform_source(
        [&watch, window] { return watch.view(window); }, true, Portal::Graphics::CullMode::NONE);

    listen(hand, window, [&watch](bool made_one) { watch.begin(made_one); });
    on_scroll(window, [&watch](double, double y) { watch.walk(0.03F * y); });
}
