#pragma once

#include "world.hpp"

/** @brief The marks and the threads, over everything else. */
inline auto make_marks(World& world, Portal::Graphics::RenderConfig where)
{
    const std::vector<Kakshya::MeshVertex> wide {
        { { -1, -1, 0 } }, { { 3, -1, 0 } }, { { -1, 3, 0 } }
    };
    const std::vector<uint32_t> one { 0, 1, 2 };
    where.vertex_shader = "threads.vert.spv";
    where.fragment_shader = "threads.frag.spv";
    where.draw_priority = 10;
    auto marks = vega.mint(StructureConfig::Object {
        .mesh = Kakshya::MeshData::from_vertices(wide, one), .render = where });

    auto draw = marks->get_render_processor();
    draw->add_binding("told", { 1, 0 });
    draw->feed("told", [&world] { return Kakshya::DataVariant(world.told); });

    using Portal::Graphics::BlendFactor;
    Portal::Graphics::BlendAttachmentConfig over;
    over.blend_enable = true;
    over.src_color_factor = BlendFactor::SRC_ALPHA;
    over.dst_color_factor = BlendFactor::ONE_MINUS_SRC_ALPHA;
    draw->set_blend_attachment(over);
    draw->disable_depth_test();
    return marks;
}
