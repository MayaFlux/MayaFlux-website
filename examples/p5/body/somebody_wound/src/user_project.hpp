#pragma once

#include "MayaFlux/MayaFlux.hpp"
#include "MayaFlux/SimulationIncludes.hpp"
#include "MayaFlux/Kakshya/Utils/SurfaceUtils.hpp"
#include "body.hpp"
#include "visit.hpp"

// The same cells as in Somebody, with the same fear, trust and breath. What is around them is in space.hpp.

/** @brief How many cells there are. The first 800 rows are skin, and every 24 after them a column inside. */
constexpr struct {
    uint32_t around = 1280;
    uint32_t rows = 800 + 20 * 24;
    uint32_t a_second = 30; ///< how often they are asked
} cells;

/** @brief The surface of the thread. sinew.glsl has the same numbers. */
constexpr struct {
    uint32_t lengths = 3000;
    uint32_t sinews = 7;
    uint32_t round = 20;
} thread;

void settings()
{
    Config::get_global_graphics_config().target_frame_rate = cells.a_second;
}

void compose()
{
    using Grid = Buffers::RelaxationGridBuffer::GridConfig;
    using Kakshya::GpuValue;

    auto window = create_window({ .title = "Somebody", .width = 1600, .height = 900 });
    window->show();

    // They begin half knowing you, no two of them alike.
    const auto begin = [](uint32_t, uint32_t) {
        return glm::vec4(0.0F, 0.0F, get_uniform_random(0.30, 0.50), get_uniform_random(0.0, 1.0));
    };

    auto body = vega.evolve(
        Grid {
            .width = cells.around,
            .height = cells.rows,
            .rule = { .state = Kakshya::GpuDataFormat::VEC4_F32, .shader = "rule.comp.spv",
                .constants = std::vector<Grid::Constant>(6, 0.0F) },
            .emit = { .state = Kakshya::GpuDataFormat::VEC4_F32,
                .shader = drawn_in("emit.glsl", Fields::middle.source),
                .constants = std::vector<Grid::Constant>(14, 0.0F) },
        },
        begin, { .target_window = window });

    auto& visit = make_persistent<Visit>();

    auto rule = body->step_processor();
    rule->feed("clock", [&visit] {
        const float passed = 1.0F / cells.a_second;
        visit.go_on(passed);
        return GpuValue { glm::vec2(visit.now, passed) }; }, 8);
    rule->feed("hand", [&visit] { return GpuValue { glm::vec4(visit.hand, visit.speed) }; }, 16);

    auto look = body->emit_processor();
    look->feed("now", [&visit] { return visit.now; }, 8);
    look->feed("down", [window] { return double(Kakshya::query_surface_extent(window).second); }, 12);
    look->feed("hand", [&visit] { return GpuValue { glm::vec4(visit.hand, visit.speed) }; }, 16);
    look->feed("eye", [&visit, window] {
        return GpuValue { glm::vec4(visit.eye, aspect_ratio(window)) }; }, 32);
    look->feed("ahead", [&visit] { return GpuValue { visit.ahead() }; }, 48);

    body->get_render_processor()->set_view_transform_source(
        [&visit, window] { return visit.view(window); }, true, Portal::Graphics::CullMode::NONE);

    // The thread is a surface, and every corner of it asks the cells where it is.
    auto sinews = vega.GeometryBuffer(vega.PointCollectionNode(std::vector<PointVertex>(1))) | Graphics;
    auto lives = std::make_shared<Buffers::RaymarchProcessor>(
        [body] { return body->get_buffer_resources().back_buffers[body->front_index()].buffer; },
        body->get_state_bytes(), Kinesis::Lattice3D { .resolution = { cells.around, cells.rows, 1 } });
    lives->set_processing_token(Buffers::ProcessingToken::GRAPHICS_BACKEND);
    add_processor(lives, sinews, Buffers::ProcessingToken::GRAPHICS_BACKEND);
    sinews->setup_rendering({ .target_window = window,
        .vertex_shader = written("sinew.vert", drawn_in("sinew.glsl", Fields::middle.source)),
        .fragment_shader = "sinew.frag.spv",
        .topology = Portal::Graphics::PrimitiveTopology::TRIANGLE_LIST });
    auto draw = sinews->get_render_processor();
    draw->add_binding("cells", { 0, 1 });
    draw->add_binding("told", { 1, 0 });
    draw->feed("told", [&visit] {
        return Kakshya::DataVariant(std::vector { glm::vec4(visit.hand, visit.now) }); });
    draw->set_vertex_range(0, thread.lengths * thread.sinews * thread.round * 6);
    draw->set_view_transform_source(
        [&visit, window] { return visit.view(window); }, true, Portal::Graphics::CullMode::NONE);

    on_mouse_move(window, [&visit, window](double x, double y) { visit.point_at(x, y, window); });
    on_scroll(window, [&visit](double, double y) { visit.walk(0.05F * y); });
}
