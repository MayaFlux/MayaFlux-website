#pragma once

#include "world.hpp"
#include <glm/gtc/noise.hpp>

// The river is two grids that read each other. One is how water wants to go, and the other is
// what it leaves: the height of the ground, the water on it, and the soil it carries.

using Grid = Buffers::RelaxationGridBuffer;
using Shaders = std::shared_ptr<Buffers::ShaderProcessor>;

struct River {
    std::shared_ptr<Grid> flow;
    std::shared_ptr<Grid> bed;
    std::shared_ptr<Buffers::GeometryBuffer> water;
};

inline void tell(World& world, const Shaders& stage, uint32_t set, uint32_t at)
{
    stage->add_binding("told", { set, at });
    stage->feed("told", [&world] { return Kakshya::DataVariant(world.told); });
}

inline void read(const Shaders& stage, const std::string& name,
    const std::shared_ptr<Buffers::VKBuffer>& from, uint32_t set, uint32_t at)
{
    stage->add_binding(name, { set, at });
    stage->bind_buffer(name, from);
}

/** @brief How high the land is before any water has come. It falls from the far corner to you. */
inline float height(glm::vec2 p)
{
    float rough = 0.0F;
    float much = 0.040F;
    for (float fine = 1.7F; fine < 40.0F; fine *= 2.1F, much *= 0.36F)
        rough += much * glm::perlin(p * fine + 7.3F);
    return 0.130F - 0.085F * p.y - 0.020F * p.x + rough;
}

inline std::shared_ptr<Grid> make_grid(uint32_t side, const std::string& rule,
    const std::string& emit, const std::function<glm::vec4(glm::vec2)>& begins)
{
    using Kakshya::GpuDataFormat;
    auto grid = std::make_shared<Grid>(Grid::GridConfig { .width = side, .height = side,
        .rule = { .state = GpuDataFormat::VEC4_F32, .shader = rule },
        .emit = { .state = GpuDataFormat::VEC4_F32, .shader = emit } });
    std::vector<glm::vec4> cells;
    for (uint32_t i = 0; i < grid->get_cell_count(); ++i) {
        const glm::vec2 c(i % side, i / side);
        cells.push_back(begins((c + 0.5F) * 2.0F / float(side) - 1.0F));
    }
    grid->seed_state(cells.data(), grid->get_state_bytes());
    grid | Graphics;
    return grid;
}

inline River make_river(World& world, Portal::Graphics::RenderConfig where)
{
    River river;
    river.flow = make_grid(made.bed, "flow.comp.spv", "flows.comp.spv",
        [](glm::vec2) { return glm::vec4(0.0F); });
    river.bed = make_grid(made.bed, "bed.comp.spv", "lies.comp.spv",
        [](glm::vec2 p) { return glm::vec4(height(p), 0.0F, 0.0F, 0.0F); });
    read(river.flow->step_processor(), "bed", river.bed, 0, 2);
    read(river.bed->step_processor(), "flow", river.flow, 0, 2);
    tell(world, river.bed->step_processor(), 0, 3);

    // The water is one surface. Each corner of it asks the bed where it is.
    where.vertex_shader = "water.vert.spv";
    where.fragment_shader = "water.frag.spv";
    where.topology = Portal::Graphics::PrimitiveTopology::TRIANGLE_LIST;
    where.draw_priority = 5;
    const auto one = vega.PointCollectionNode(std::vector<PointVertex>(3));
    river.water = vega.GeometryBuffer(one) | Graphics;
    river.water->setup_rendering(where);
    auto draw = river.water->get_render_processor();
    draw->set_vertex_range(0, 6 * (made.bed - 1) * (made.bed - 1));
    tell(world, draw, 1, 0);
    read(draw, "bed", river.bed, 1, 1);
    draw->set_view_cell(world.you->view(), true, Portal::Graphics::CullMode::NONE);

    using Portal::Graphics::BlendFactor;
    Portal::Graphics::BlendAttachmentConfig over;
    over.blend_enable = true;
    over.src_color_factor = BlendFactor::ONE;
    over.dst_color_factor = BlendFactor::ONE_MINUS_SRC_ALPHA;
    draw->set_blend_attachment(over);
    return river;
}

/** @brief The ground stands on the bed. Where it is wet it lives, and its roots hold the bed. */
inline std::shared_ptr<Grid> make_ground(World& world, const River& river)
{
    auto ground = make_grid(made.side, "rule.comp.spv", "show.comp.spv",
        [](glm::vec2) { return glm::vec4(0.0F, get_uniform_random(0.75, 1.0), 0.0F, 0.0F); });
    const std::vector<Shaders> stages { ground->step_processor(), ground->emit_processor() };
    for (const auto& stage : stages) {
        read(stage, "bed", river.bed, 0, 2);
        tell(world, stage, 0, 3);
    }
    read(river.bed->step_processor(), "ground", ground, 0, 4);
    return ground;
}

/** @brief Each cell of the ground is a few crumbs, and each of them asks the ground where it lies. */
inline auto make_crumbs(World& world, const std::shared_ptr<Grid>& ground,
    Portal::Graphics::RenderConfig where)
{
    where.vertex_shader = "grain.vert.spv";
    where.fragment_shader = "grain.frag.spv";
    const auto one = vega.PointCollectionNode(std::vector<PointVertex>(1));
    auto crumbs = vega.GeometryBuffer(one) | Graphics;
    crumbs->setup_rendering(where);
    auto draw = crumbs->get_render_processor();
    draw->set_vertex_range(0, made.side * made.side * made.crumbs);
    tell(world, draw, 1, 0);
    read(draw, "ground", ground, 1, 1);
    draw->set_view_cell(world.you->view(), true, Portal::Graphics::CullMode::NONE);
    return crumbs;
}
