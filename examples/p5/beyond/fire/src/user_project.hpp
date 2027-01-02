#pragma once

#include "fire.hpp"

// Hold the left button on the knot, and it catches fire. Your hand moves the air, and circles turn it.
// W, A, S, D, Q and E take you round, and the right button looks.

const Kinesis::NavigationConfig eyes { .initial_eye = { 0.60F, 0.60F, 3.15F },
    .initial_target = { 0.0F, 1.12F, 0.0F }, .fov_radians = made.lens, .near_plane = 0.01F,
    .far_plane = 20.0F, .move_speed = 0.5F };

using Sight = std::shared_ptr<Buffers::MeshBuffer>;

/** @brief Sets it all going, wherever it is drawn. Once there is something to see, you are told. */
inline void begin(World& world, const Portal::Graphics::RenderConfig& where,
    const std::function<void(const Sight&)>& then = {})
{
    auto fabric = store(create_fabric("fire"));
    world.you = make_persistent_shared<Nexus::Locus>(
        eyes, 1.0F, [](const Nexus::PerceptionContext&) {}, [](const Nexus::InfluenceContext&) {});
    fabric->wire(world.you).finalise();
    fabric->commit_every(1.0 / 60.0, Vruta::ProcessingToken::FRAME_ACCURATE);

    const size_t room = made.air.x * made.air.y * made.air.z * sizeof(glm::vec4);
    auto burning = vega.VKBuffer(room, Buffers::VKBuffer::Usage::COMPUTE) | Graphics;
    auto pipeline = create_buffer_pipeline();
    auto goes_on = Kriya::BufferOperation::modify_buffer(burning,
        [&world](const std::shared_ptr<Buffers::VKBuffer>&) { world.go_on(1.0F / made.a_second); });
    goes_on.as_streaming();
    *pipeline >> std::move(goes_on);
    pipeline->with_lifecycle(
        [&world, where, burning, then](uint32_t cycle) {
            if (cycle == 0) {
                store(make_air(world, burning));
                const auto sight = store(make_sight(world, burning, where));
                hear(world, 0, burning);
                hear(world, 1, burning);
                if (then)
                    then(sight);
            }
        },
        nullptr);
    pipeline->execute_frame_rate();
}

void settings() { Config::get_global_graphics_config().target_frame_rate = made.a_second; }

void compose()
{
    auto window = create_window({ .title = "Fire", .width = 1280, .height = 720 });
    window->show();
    auto& world = make_persistent<World>();
    begin(world, { .target_window = window }, [&world, window](const Sight& sight) {
        const auto flies = bind_fly_preset(window, sight->get_render_processor(), eyes).first;
        world.you->follow([flies] {
            auto [stands, lens] = flies->read();
            stands[3].y = std::max(stands[3].y, 0.10F);
            return Kinesis::Viewpoint { stands, lens };
        });
    });
    const auto measure = [&world, window] {
        const auto& size = window->get_state();
        world.window = { size.current_width, size.current_height };
    };
    schedule_metro(1.0 / 60.0, measure, "window", Vruta::ProcessingToken::FRAME_ACCURATE);

    on_mouse_move(window, [&world](double x, double y) { world.point(x, y); });
    on_mouse_pressed(window, IO::MouseButtons::Left, [&world](double x, double y) {
        world.point(x, y);
        world.lights = true; });
    on_mouse_released(window, IO::MouseButtons::Left,
        [&world](double, double) { world.lights = false; });
}
