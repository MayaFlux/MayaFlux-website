#pragma once

#include "MayaFlux/MayaFlux.hpp"
#include "MayaFlux/SimulationIncludes.hpp"
#include "MayaFlux/Kakshya/Utils/SurfaceUtils.hpp"
#include "visit.hpp"

// The cells of Somebody, with the same fear, trust and breath. Here each of them lives behind a window.

/** @brief How many cells there are. The first 1600 rows are windows, and every 24 after them a line below. */
constexpr struct {
    uint32_t around = 1280;
    uint32_t rows = 1600 + 20 * 24;
    uint32_t a_second = 30; ///< how often they are asked
} cells;

void settings()
{
    Config::get_global_graphics_config().target_frame_rate = cells.a_second;
}

void compose()
{
    using Grid = Buffers::RelaxationGridBuffer::GridConfig;
    using Kakshya::GpuDataFormat;
    using Kakshya::GpuValue;

    auto window = create_window({ .title = "Somebody: a city at night", .width = 1600, .height = 900 });
    window->show();

    auto town = std::make_shared<Buffers::RelaxationGridBuffer>(Grid {
        .width = cells.around,
        .height = cells.rows,
        .rule = { .state = GpuDataFormat::VEC4_F32, .shader = "rule.comp.spv",
            .constants = std::vector<Grid::Constant>(6, 0.0F) },
        .emit = { .state = GpuDataFormat::VEC4_F32, .shader = "show.comp.spv" },
    });

    // They begin half knowing you, no two of them alike.
    std::vector<glm::vec4> begin(town->get_cell_count());
    for (auto& cell : begin)
        cell = { 0.0F, 0.0F, get_uniform_random(0.30, 0.50), get_uniform_random(0.0, 1.0) };
    town->seed_state(begin.data(), town->get_state_bytes());
    register_graphics_buffer(town);

    auto& visit = make_persistent<Visit>();

    auto rule = town->step_processor();
    rule->feed("clock", [&visit] {
        const float passed = 1.0F / cells.a_second;
        visit.go_on(passed);
        return GpuValue { glm::vec2(visit.now, passed) }; }, 8);
    rule->feed("hand", [&visit] { return GpuValue { glm::vec4(visit.hand, visit.speed) }; }, 16);

    // One triangle, as large as the window. It looks the cells up in the town's own memory.
    const std::vector<Kakshya::MeshVertex> wide { { { -1, -1, 0 } }, { { 3, -1, 0 } }, { { -1, 3, 0 } } };
    const std::vector<uint32_t> one { 0, 1, 2 };
    auto night = vega.mint(StructureConfig::Object {
        .mesh = Kakshya::MeshData::from_vertices(wide, one),
        .render = { .target_window = window, .vertex_shader = "night.vert.spv",
            .fragment_shader = "night.frag.spv" },
    });
    auto draw = night->get_render_processor();
    draw->bind_buffer("town", town);
    draw->add_binding("told", { 1, 1 });
    draw->feed("told", [&visit, window] {
        const auto down = Kakshya::query_surface_extent(window).second;
        const float pixel = 2.0F * std::tan(pace.angle * 0.5F) / down;
        return Kakshya::DataVariant(std::vector { glm::vec4(visit.now, pixel, 0.0F, 0.0F) }); });
    draw->set_view_transform_source(
        [&visit, window] { return visit.view(aspect_ratio(window)); }, true, Portal::Graphics::CullMode::NONE);

    on_mouse_move(window, [&visit, window](double x, double y) { visit.point_at(x, y, window); });
    on_scroll(window, [&visit](double, double y) { visit.walk(0.05F * y); });
}
