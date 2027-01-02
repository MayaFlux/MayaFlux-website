#pragma once

#include "fire.hpp"

// What the fire leaves. Seeds fly off what burns, and come down with the ash. Later something comes up.

using Grid = Buffers::RelaxationGridBuffer;
using Store = std::shared_ptr<Buffers::VKBuffer>;

struct After {
    std::shared_ptr<Grid> seeds;
    std::shared_ptr<Grid> ground;
};

inline void give(const Shaders& stage, const std::string& name, const Store& from, uint32_t set,
    uint32_t at)
{
    stage->add_binding(name, { set, at });
    stage->bind_buffer(name, from);
}

inline std::shared_ptr<Grid> make_grid(uint32_t side, const std::string& rule)
{
    using Kakshya::GpuDataFormat;
    auto grid = std::make_shared<Grid>(Grid::GridConfig { .width = side, .height = side,
        .rule = { .state = GpuDataFormat::VEC4_F32, .shader = rule },
        .emit = { .state = GpuDataFormat::VEC4_F32, .shader = "told_on.comp.spv" } });
    const std::vector<glm::vec4> nothing(grid->get_cell_count());
    grid->seed_state(nothing.data(), grid->get_state_bytes());
    grid | Graphics;
    return grid;
}

inline After make_after(World& world, const Store& burning, const Store& wind)
{
    auto landed = vega.VKBuffer(
                      made.side * made.side * sizeof(uint32_t), Buffers::VKBuffer::Usage::COMPUTE)
        | Graphics;
    After after { make_grid(made.seeds, "seed.comp.spv"), make_grid(made.side, "ground.comp.spv") };
    const std::vector<Shaders> stages { after.seeds->step_processor(), after.ground->step_processor() };
    for (const auto& stage : stages) {
        tell(world, stage, 0, 2);
        give(stage, "burning", burning, 0, 3);
        give(stage, "landed", landed, 0, 4);
    }
    give(after.seeds->step_processor(), "wind", wind, 0, 5);
    return after;
}

/** @brief Draws one thing from each cell of a grid, over what you see through the air. */
inline auto make_points(World& world, const Store& burning, const Store& from, uint32_t many,
    const std::string& shader, Portal::Graphics::RenderConfig where)
{
    where.vertex_shader = shader;
    where.fragment_shader = "point_of.frag.spv";
    where.draw_priority = 5;
    const auto one = vega.PointCollectionNode(std::vector<PointVertex>(1));
    auto points = vega.GeometryBuffer(one) | Graphics;
    points->setup_rendering(where);
    auto draw = points->get_render_processor();
    draw->set_vertex_range(0, many);
    tell(world, draw, 1, 0);
    read(draw, burning, 1, 1);
    give(draw, "from", from, 1, 2);
    draw->set_view_cell(world.you->view(), true, Portal::Graphics::CullMode::NONE);

    // What glows adds to what is behind it, and what only stands there covers it.
    using Portal::Graphics::BlendFactor;
    Portal::Graphics::BlendAttachmentConfig over;
    over.blend_enable = true;
    over.src_color_factor = BlendFactor::ONE;
    over.dst_color_factor = BlendFactor::ONE_MINUS_SRC_ALPHA;
    draw->set_blend_attachment(over);
    return points;
}
