#pragma once

#include "sound.hpp"
#include "MayaFlux/Kakshya/Utils/SurfaceUtils.hpp"

// Hold the left button on the land, and it gives water.
// W, A, S, D, Q and E take you through it, and the right button looks round.

const Kinesis::NavigationConfig eyes { .initial_eye = { 0.55F, 0.72F, 1.05F },
    .initial_target = { -0.25F, 0.06F, -0.15F }, .fov_radians = 0.80F, .near_plane = 0.01F,
    .far_plane = 20.0F, .move_speed = 0.5F };

using Drawn = std::shared_ptr<Buffers::GeometryBuffer>;

/** @brief Sets it all going, wherever it is drawn. Once the river is there, you are told. */
inline void begin(World& world, const Portal::Graphics::RenderConfig& where,
    const std::function<void(const River&, const Drawn&)>& then)
{
    auto fabric = store(create_fabric("land"));
    world.you = make_persistent_shared<Nexus::Locus>(
        eyes, 1.0F, [](const Nexus::PerceptionContext&) {}, [](const Nexus::InfluenceContext&) {});
    fabric->wire(world.you).finalise();
    fabric->commit_every(1.0 / 60.0, Vruta::ProcessingToken::FRAME_ACCURATE);

    auto clock = vega.VKBuffer(16, Buffers::VKBuffer::Usage::COMPUTE) | Graphics;
    auto pipeline = create_buffer_pipeline();
    auto goes_on = Kriya::BufferOperation::modify_buffer(clock,
        [&world](const std::shared_ptr<Buffers::VKBuffer>&) { world.go_on(1.0F / made.a_second); });
    goes_on.as_streaming();
    *pipeline >> std::move(goes_on);
    pipeline->with_lifecycle(
        [&world, where, then](uint32_t cycle) {
            if (cycle == 0) {
                const auto river = make_river(world, where);
                const auto ground = store(make_ground(world, river));
                const auto crumbs = store(make_crumbs(world, ground, where));
                store(river.flow);
                store(river.bed);
                store(river.water);
                hear(world, 0, river, ground);
                hear(world, 1, river, ground);
                then(river, crumbs);
            }
        },
        nullptr);
    pipeline->execute_frame_rate();
}

void settings() { Config::get_global_graphics_config().target_frame_rate = made.a_second; }

void compose()
{
    auto window = create_window({ .title = "The river", .width = 1280, .height = 720,
        .clear_color = { 0.74F, 0.76F, 0.72F, 1.0F } });
    window->show();
    auto& world = make_persistent<World>();

    // You fly, and stay above the ground.
    begin(world, { .target_window = window },
        [&world, window](const River&, const Drawn& crumbs) {
            const auto draw = crumbs->get_render_processor();
            const auto flies = bind_fly_preset(window, draw, eyes).first;
            draw->set_view_cell(world.you->view(), true, Portal::Graphics::CullMode::NONE);
            world.you->follow([flies] {
                auto [stands, lens] = flies->read();
                stands[3].y = std::max(stands[3].y, 0.12F);
                return Kinesis::Viewpoint { stands, lens };
            });
        });

    const auto measure = [&world, window] {
        const auto& size = window->get_state();
        world.window = { size.current_width, size.current_height };
        world.pixels = Kakshya::query_surface_extent(window).second;
    };
    schedule_metro(1.0 / 60.0, measure, "window", Vruta::ProcessingToken::FRAME_ACCURATE);

    on_mouse_move(window, [&world](double x, double y) { world.point(x, y); });
    on_mouse_pressed(window, IO::MouseButtons::Left, [&world](double x, double y) {
        world.point(x, y);
        world.gives = true; });
    on_mouse_released(window, IO::MouseButtons::Left,
        [&world](double, double) { world.gives = false; });
}
