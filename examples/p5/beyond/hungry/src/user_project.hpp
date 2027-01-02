#pragma once

#include "world.hpp"
#include "MayaFlux/Kakshya/Utils/SurfaceUtils.hpp"
#include "bodies.hpp"
#include "hungry.hpp"
#include "marks.hpp"
#include "memory.hpp"
#include "sound.hpp"

// Draw a thread from one mark to another. Hold the left button on the ground to give it life.
// Then let go.
// W, A, S, D, Q and E take you through it, and the right button looks round.

const Kinesis::NavigationConfig eyes {
    .initial_eye = { 1.35F, 0.80F, 1.75F },
    .initial_target = { 0.0F, 0.10F, 0.0F },
    .fov_radians = 0.80F,
    .near_plane = 0.01F,
    .far_plane = 20.0F,
    .move_speed = 0.5F,
};

using Ground = std::shared_ptr<Buffers::RelaxationGridBuffer>;

/** @brief Makes the bodies and joins them, in the first cycle, on the thread that runs them. */
inline Ground join(World& world, Herd& all, const std::shared_ptr<Nexus::Fabric>& fabric,
    const std::shared_ptr<Buffers::VKBuffer>& between, const Portal::Graphics::RenderConfig& where)
{
    auto ground = make_ground(world, between, all.told, where);
    store(make_swarm(world, make_air(world, between, ground, all.told), where));
    store(make_hungry(world, all, fabric, between, where));
    store(make_marks(world, where));
    store(make_memory(world, all, fabric, ground));
    hear(world, 0, between, ground, all.told);
    hear(world, 1, between, ground, all.told);
    return ground;
}

/** @brief Sets it all going, wherever it is drawn. Once the ground is there, you are told. */
inline Herd& begin(World& world, const Portal::Graphics::RenderConfig& where,
    const std::function<void(const Ground&)>& then)
{
    auto fabric = store(create_fabric("land"));
    world.you = make_persistent_shared<Nexus::Locus>(
        eyes, 1.0F, [](const Nexus::PerceptionContext&) {}, [](const Nexus::InfluenceContext&) {});
    fabric->wire(world.you).finalise();
    fabric->commit_every(1.0 / 60.0, Vruta::ProcessingToken::FRAME_ACCURATE);

    auto& all = make_persistent<Herd>();
    const size_t room
        = made.lands + made.air.x * made.air.y * made.air.z + 2 * made.floor + herd.most;
    auto between = vega.VKBuffer(room * sizeof(uint32_t), Buffers::VKBuffer::Usage::COMPUTE)
        | Graphics;

    auto pipeline = create_buffer_pipeline();
    auto goes_on = Kriya::BufferOperation::modify_buffer(between,
        [&world](const std::shared_ptr<Buffers::VKBuffer>&) { world.go_on(1.0F / made.a_second); });
    goes_on.as_streaming();
    *pipeline >> std::move(goes_on);
    pipeline->with_lifecycle(
        [&world, &all, fabric, between, where, then](uint32_t cycle) {
            if (cycle == 0)
                then(join(world, all, fabric, between, where));
        },
        nullptr);
    pipeline->execute_frame_rate();
    return all;
}

void settings()
{
    Config::get_global_graphics_config().target_frame_rate = made.a_second;
}

void compose()
{
    auto window = create_window({ .title = "The hungry", .width = 1280, .height = 720,
        .clear_color = { 0.74F, 0.76F, 0.72F, 1.0F } });
    window->show();
    auto& world = make_persistent<World>();

    // You fly, and stay above the ground.
    begin(world, { .target_window = window }, [&world, window](const Ground& ground) {
        const auto draw = ground->get_render_processor();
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
        world.press(); });
    on_mouse_released(window, IO::MouseButtons::Left, [&world](double x, double y) {
        world.point(x, y);
        world.release(); });
}
