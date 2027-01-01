#pragma once

#include "MayaFlux/MayaFlux.hpp"
#include "MayaFlux/SimulationIncludes.hpp"
#include "MayaFlux/Kakshya/Utils/SurfaceUtils.hpp"
#include <complex>
#include "hand.hpp"

// One mark, and everything it is made of is cut stone. Draw another with the left button.

constexpr struct {
    uint32_t across = 1280;
    uint32_t down = 1536;
    uint32_t a_second = 30;
    float size = 1.55F; ///< how large the mark is when you are outside
} drops;

/** @brief How far in you are. It leads you in and out, until you scroll. */
struct Going {
    float now = 0.0F;
    float deep = 0.0F; ///< how many marks down
    bool led = true;

    void go_on(float seconds)
    {
        now += seconds;
        if (!led)
            return;
        const float in = 0.62F * glm::smoothstep(6.0F, 15.0F, now) + 0.55F * glm::smoothstep(17.0F, 28.0F, now);
        deep = in * (1.0F - glm::smoothstep(29.0F, 36.0F, now));
    }

    void walk(float steps)
    {
        led = false;
        deep = std::max(deep + steps, 0.0F);
    }

    /** @brief From the hand on: where it was drawn, and then to the middle. */
    void begin(bool made_one)
    {
        now = made_one ? 2.7F : 0.0F;
        deep = 0.0F;
        led = true;
    }

    [[nodiscard]] float outermost() const { return std::max(std::floor(deep) - 1.0F, 0.0F); }

    /** @brief Where the outermost mark is in the window. */
    [[nodiscard]] glm::vec4 from(const Hand& hand) const
    {
        if (hand.down)
            return { 1.0F, 0.0F, 0.0F, 0.0F };
        const auto& mark = hand.mark;
        const float settled = hand.yours ? glm::smoothstep(2.7F, 3.9F, now) : 1.0F;
        const float whole = glm::mix(hand.stroke.drawn_size, drops.size, settled);
        const auto at = hand.stroke.drawn_at * (1.0F - settled);
        const Turn a = mark.parts[mark.chosen].first;
        const Turn size = whole * std::exp(-(deep - outermost()) * std::log(a));
        const Turn moved = -size * mark.middle + whole * mark.middle * (1.0F - glm::smoothstep(0.0F, 1.0F, deep));
        return { size.real(), size.imag(), moved.real() + at.x, moved.imag() + at.y };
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

    auto window = create_window({ .title = "One mark: shards", .width = 1600, .height = 900,
        .clear_color = { 0.74F, 0.78F, 0.82F, 1.0F } });
    window->show();

    auto drawn = vega.evolve(
        Grid {
            .width = drops.across,
            .height = drops.down,
            .rule = { .state = Kakshya::GpuDataFormat::VEC4_F32, .shader = "keep.comp.spv" },
            .emit = { .state = Kakshya::GpuDataFormat::VEC4_F32, .shader = "shards.comp.spv",
                .constants = std::vector<Grid::Constant>(10, 0.0F) },
        },
        [](uint32_t, uint32_t) { return glm::vec4(0.0F); }, { .target_window = window });

    auto& hand = make_persistent<Hand>();
    auto& going = make_persistent<Going>();
    auto& state = make_persistent<std::vector<glm::vec4>>(drops.across * drops.down);

    schedule_metro(1.0 / 60.0, [&hand, &state, drawn] {
        hand.go_on(1.0F / drops.a_second);
        if (!hand.fresh)
            return;
        hand.tell(state);
        drawn->seed_state(state.data(), state.size() * sizeof(glm::vec4)); }, "hand", Vruta::ProcessingToken::FRAME_ACCURATE);

    auto look = drawn->emit_processor();
    look->feed("written", [&going, &hand] {
        if (!hand.down)
            going.go_on(1.0F / drops.a_second);
        return hand.down || hand.yours ? 1.0F : glm::smoothstep(0.6F, 2.6F, going.now); }, 8);
    look->feed("aspect", [window] { return aspect_ratio(window); }, 12);
    look->feed("from", [&going, &hand] { return GpuValue { going.from(hand) }; }, 16);
    look->feed("down", [window] { return double(Kakshya::query_surface_extent(window).second); }, 32);
    look->feed("chosen", [&hand] { return float(hand.mark.chosen); }, 36);
    look->feed("first", [&going] { return going.outermost() < 0.5F ? 1.0F : 0.0F; }, 40);
    look->feed("now", [&going, &hand] { return hand.down ? 0.0F : going.now; }, 44);

    listen(hand, window, [&going](bool made_one) { going.begin(made_one); });
    on_scroll(window, [&going](double, double y) { going.walk(0.04F * y); });
}
