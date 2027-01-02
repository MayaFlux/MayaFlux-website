#pragma once

#include "MayaFlux/MayaFlux.hpp"
#include "MayaFlux/Buffers/State/RaymarchProcessor.hpp"
#include "MayaFlux/SimulationIncludes.hpp"
#include <complex>
#include "hand.hpp"

// One mark, hung in water and let go. Move your hand to stir it. Draw another with the left button.

constexpr struct {
    glm::uvec3 cells { 168, 144, 96 }; ///< each of them keeps how the water goes, and carries one drop
    glm::vec3 half { 1.75F, 1.5F, 1.0F }; ///< the water, from its middle
    float heavier = 4.0F; ///< how much heavier than water the ink is
    uint32_t a_second = 30;
    float angle = 0.72F;
    float away = 4.3F;
} tank;

/** @brief The water, your hand in it, and where you look from. */
struct Water {
    float now = 0.0F;
    float in = 0.0F; ///< how far you have gone towards it
    bool led = true;
    glm::vec3 hand { 9.0F, 0.0F, 0.0F };
    glm::vec3 goes { 0.0F }; ///< which way your hand goes, and how quickly
    std::vector<glm::vec4> told = std::vector<glm::vec4>(made.many + made.steps + 4);

    void begin(bool made_one) { *this = { .now = made_one ? 2.7F : 0.0F }; }

    void walk(float steps)
    {
        led = false;
        in = std::clamp(in + steps, 0.0F, 1.0F);
    }

    [[nodiscard]] bool held(const Hand& by) const { return by.down || now < 3.4F; }

    [[nodiscard]] glm::vec3 sees() const
    {
        return { 0.0F, -0.25F * glm::smoothstep(5.0F, 12.0F, now), 0.0F };
    }

    [[nodiscard]] glm::vec3 eye() const
    {
        const float round = 1.9F * glm::smoothstep(5.0F, 34.0F, now);
        const float far = glm::mix(tank.away, 1.25F, in);
        return sees() + far * glm::vec3(std::sin(round), 0.18F * std::sin(round), std::cos(round));
    }

    [[nodiscard]] Kinesis::ViewTransform view(float aspect) const
    {
        return Kinesis::look_at_perspective(eye(), sees(), tank.angle, aspect, 0.02F, 20.0F);
    }

    void go_on(const Hand& by, float seconds)
    {
        if (!by.down)
            now += seconds;
        if (led)
            in = 0.72F * glm::smoothstep(7.5F, 14.0F, now) - 0.4F * glm::smoothstep(17.0F, 23.0F, now);

        // Your hand is as far away as what you look at.
        const auto ahead = glm::normalize(sees() - eye());
        const auto right = glm::normalize(glm::cross(ahead, glm::vec3(0.0F, 1.0F, 0.0F)));
        const float reach = glm::distance(sees(), eye()) * std::tan(tank.angle * 0.5F);
        const auto there = sees() + reach * (right * by.at.x + glm::cross(right, ahead) * by.at.y);
        goes = glm::mix(goes, (there - hand) / seconds, 0.5F);
        if (held(by) || glm::length(goes) > 9.0F)
            goes = glm::vec3(0.0F);
        // Water does not follow a hand for long.
        goes *= std::min(1.0F, 1.3F / std::max(glm::length(goes), 0.01F));
        hand = there;
    }

    /** @brief What the water is told: your stroke, and your hand. */
    void tell(Hand& by, float seconds)
    {
        by.tell(told);
        const float reach = tank.away * std::tan(tank.angle * 0.5F);
        const float settled = by.down ? 0.0F : by.yours ? glm::smoothstep(2.7F, 3.3F, now) : 1.0F;
        const auto at = by.stroke.drawn_at * reach * (1.0F - settled) + glm::vec2(0.0F, 0.42F) * settled;
        const float size = by.down ? reach : glm::mix(by.stroke.drawn_size * reach, 1.95F, settled);
        for (auto& m : std::span(told).subspan(made.many, made.steps))
            m = { m.x * size + at.x, m.y * size + at.y, m.z * size * 0.8F, m.w };

        const float there = by.down || by.yours ? 1.0F : glm::smoothstep(0.6F, 2.6F, now);
        const auto head = std::span(told).last(4);
        head[0] = { held(by) ? 1.0F : 0.0F, now - 3.4F, seconds, there };
        head[1] = glm::vec4(hand, 0.0F);
        head[2] = glm::vec4(goes, 0.0F);
        head[3] = glm::vec4(-tank.half, 0.0F);
    }
};

void settings()
{
    Config::get_global_graphics_config().target_frame_rate = tank.a_second;
}

void compose()
{
    auto window = create_window({ .title = "One mark: let go in water", .width = 1600, .height = 900,
        .clear_color = { 0.80F, 0.84F, 0.82F, 1.0F } });
    window->show();

    auto& hand = make_persistent<Hand>();
    auto& water = make_persistent<Water>();
    water.tell(hand, 1.0F / tank.a_second);

    const Kinesis::Lattice3D lattice { .resolution = tank.cells,
        .bounds = { .min = -tank.half, .max = tank.half } };
    auto volume = vega.VolumeGridBuffer(lattice);
    const auto velocity = volume->declare_vector("velocity");
    const auto divergence = volume->declare_scratch("divergence");
    const auto pressure = volume->declare_scalar("pressure");
    const auto weight = volume->declare_scalar("weight");
    const auto ink = volume->declare_vector("ink");
    volume | Graphics;

    const Kinesis::SpatialField nothing { [](glm::vec3) { return 0.0F; } };
    const Kinesis::VectorField still { [](glm::vec3) { return glm::vec3(0.0F); } };
    volume->seed(velocity, still);
    volume->seed(pressure, nothing);
    volume->seed(weight, nothing);
    volume->seed(ink, still);

    const auto tell = [&water](const auto& stage) {
        stage->add_binding("told", { 0, 4 });
        stage->feed("told", [&water] { return Kakshya::DataVariant(water.told); });
    };
    tell(volume->influx(weight, {}, "weigh.comp.spv"));
    tell(volume->influx(velocity, {}, "stir.comp.spv"));
    volume->setup_flow({
        .velocity = velocity,
        .divergence = divergence,
        .pressure = pressure,
        .time_step = 1.0F / tank.a_second,
        .jacobi_iterations = 30,
        .carried = { { weight, 0.9995F } },
        .buoyancy = { { .temperature = weight, .density = weight,
            .temperature_gain = 0.0F, .density_gain = tank.heavier } },
    });
    tell(create_processor<Buffers::AdvectProcessor>(volume, velocity, ink, "carry.comp.spv"));

    // One point, drawn as many times as there are drops. Each asks the water where it is.
    auto drops = vega.GeometryBuffer(vega.PointCollectionNode(std::vector<PointVertex>(1))) | Graphics;
    auto places = std::make_shared<Buffers::RaymarchProcessor>(
        [volume] { return volume->read_handle("ink"); }, volume->get_field_bytes("ink"), lattice);
    places->set_processing_token(Buffers::ProcessingToken::GRAPHICS_BACKEND);
    add_processor(places, drops, Buffers::ProcessingToken::GRAPHICS_BACKEND);
    drops->setup_rendering({ .target_window = window,
        .vertex_shader = "drop.vert.spv", .fragment_shader = "drop.frag.spv" });

    using Portal::Graphics::BlendFactor;
    Portal::Graphics::BlendAttachmentConfig through;
    through.blend_enable = true;
    through.src_color_factor = BlendFactor::DST_COLOR; // what is behind, as far as it is let through
    through.dst_color_factor = BlendFactor::ZERO;
    auto draw = drops->get_render_processor();
    draw->add_binding("ink", { 0, 1 });
    draw->set_blend_attachment(through);
    draw->disable_depth_test();
    draw->set_vertex_range(0, volume->get_cell_count());
    draw->set_view_transform_source(
        [&water, window] { return water.view(aspect_ratio(window)); }, false,
        Portal::Graphics::CullMode::NONE);

    schedule_metro(1.0 / 60.0, [&hand, &water] {
        const float passed = 1.0F / tank.a_second;
        hand.go_on(passed);
        water.go_on(hand, passed);
        water.tell(hand, passed); }, "water", Vruta::ProcessingToken::FRAME_ACCURATE);

    listen(hand, window, [&water](bool made_one) { water.begin(made_one); });
    on_scroll(window, [&water](double, double y) { water.walk(0.03F * y); });
}
