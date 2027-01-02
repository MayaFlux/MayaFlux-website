#pragma once

#include "MayaFlux/MayaFlux.hpp"
#include "MayaFlux/SimulationIncludes.hpp"
#include "MayaFlux/Kakshya/Utils/SurfaceUtils.hpp"
#include <complex>
#include "hand.hpp"

// Choose a picture, and it is painted in one mark. Go nearer, and the marks get finer.
// Draw another with the left button.

constexpr struct {
    uint32_t across = 1280;
    uint32_t down = 2048;
    uint32_t a_second = 30;
    uint32_t picture = 1024; ///< where the picture begins, after the mark
    uint32_t longest = 1600; ///< its longer side, as it is kept
    glm::vec2 into { 0.633F, 0.374F }; ///< the place you are led to, from the top left
} drops;

/** @brief Lays a picture down behind the mark, one place to each of its points. */
inline void lay(const std::vector<uint8_t>& pixels, uint32_t w, uint32_t h,
    std::vector<glm::vec4>& state)
{
    const uint32_t most = state.size() - drops.picture;
    const float fits = std::min(
        { 1.0F, float(drops.longest) / std::max(w, h), std::sqrt(float(most) / w / h) });
    const uint32_t wide = w * fits;
    const uint32_t high = h * fits;
    state[drops.picture - 1] = { wide, high, 0.0F, 0.0F };
    for (uint32_t y = 0; y < high; ++y) {
        for (uint32_t x = 0; x < wide; ++x) {
            const size_t from = (size_t(y / fits) * w + size_t(x / fits)) * 4;
            const glm::vec3 seen { pixels[from], pixels[from + 1], pixels[from + 2] };
            const auto light = glm::pow(seen / 255.0F, glm::vec3(2.2F));
            state[drops.picture + y * wide + x] = glm::vec4(light, 1.0F);
        }
    }
}

/** @brief How near you are, and where. */
struct Near {
    float now = 0.0F;
    float in = 0.0F; ///< how many times you have come twice as near
    glm::vec2 at { 0.5F }; ///< what is in the middle of the window
    bool led = true;

    void go_on(float seconds)
    {
        now += seconds;
        if (!led)
            return;
        in = 4.1F * (glm::smoothstep(13.0F, 26.0F, now) - glm::smoothstep(28.5F, 35.0F, now));
        // The place stays where it is in the window, until it is in the middle.
        at = glm::mix(drops.into, glm::vec2(0.5F), std::exp2(-1.6F * in));
    }

    /** @brief Nearer to where your hand is, or further. */
    void walk(float steps, glm::vec2 hand, float shape)
    {
        led = false;
        now = std::max(now, 12.0F);
        const glm::vec2 off = glm::vec2(hand.x, -hand.y) * 0.5F / glm::vec2(shape, 1.0F);
        const glm::vec2 under = at + off * std::exp2(-in);
        in = std::clamp(in + steps, 0.0F, 9.0F);
        at = in > 0.0F ? under - off * std::exp2(-in) : glm::vec2(0.5F);
    }

    /** @brief How small the marks are allowed to be: first one, and then more and more. */
    [[nodiscard]] float finest() const { return 7.0F * glm::smoothstep(2.6F, 12.0F, now); }
    void begin(bool made_one) { *this = { .now = made_one ? 2.6F : 0.0F }; }
};

void settings()
{
    Config::get_global_graphics_config().target_frame_rate = drops.a_second;
}

void compose()
{
    using Grid = Buffers::RelaxationGridBuffer::GridConfig;
    using Kakshya::GpuValue;

    const auto picture = choose_image();
    if (!picture)
        return;

    auto window = create_window({ .title = "One mark: your picture", .width = 1600, .height = 900,
        .clear_color = { 0.83F, 0.79F, 0.70F, 1.0F } });
    window->show();

    auto paint = vega.evolve(
        Grid {
            .width = drops.across,
            .height = drops.down,
            .rule = { .state = Kakshya::GpuDataFormat::VEC4_F32, .shader = "keep.comp.spv" },
            .emit = { .state = Kakshya::GpuDataFormat::VEC4_F32, .shader = "paint.comp.spv",
                .constants = std::vector<Grid::Constant>(10, 0.0F) },
        },
        [](uint32_t, uint32_t) { return glm::vec4(0.0F); }, { .target_window = window });

    auto& hand = make_persistent<Hand>();
    auto& near = make_persistent<Near>();
    auto& state = make_persistent<std::vector<glm::vec4>>(drops.across * drops.down);
    lay(picture->get_pixel_data(), picture->get_width(), picture->get_height(), state);
    const float shape = float(picture->get_width()) / picture->get_height();

    schedule_metro(1.0 / 60.0, [&hand, &state, paint] {
        hand.go_on(1.0F / drops.a_second);
        if (!hand.fresh)
            return;
        hand.tell(state);
        paint->seed_state(state.data(), state.size() * sizeof(glm::vec4)); },
        "hand", Vruta::ProcessingToken::FRAME_ACCURATE);

    auto look = paint->emit_processor();
    look->feed("now", [&near, &hand] {
        if (!hand.down)
            near.go_on(1.0F / drops.a_second);
        return hand.down ? 0.0F : near.now; }, 8);
    look->feed("aspect", [window] { return aspect_ratio(window); }, 12);
    look->feed("where", [&near] {
        return GpuValue { glm::vec4(near.at, near.in, near.finest()) }; }, 16);
    look->feed("drawn", [&hand] {
        const auto& made_one = hand.stroke;
        return GpuValue { hand.down ? glm::vec4(0.0F, 0.0F, 1.0F, 1.0F)
                                    : glm::vec4(made_one.drawn_at, made_one.drawn_size, 0.0F) }; }, 32);
    look->feed("down", [window] {
        return double(Kakshya::query_surface_extent(window).second); }, 48);

    listen(hand, window, [&near](bool made_one) { near.begin(made_one); });
    on_scroll(window, [&near, &hand, shape](double, double y) {
        near.walk(0.05F * y, hand.at, shape); });
}
