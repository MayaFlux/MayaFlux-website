#pragma once

#include "world.hpp"

// The ground, the air and the swarm. Each runs by itself, and can read the others.

using Shaders = std::shared_ptr<Buffers::ShaderProcessor>;

/** @brief Lets a stage read the world, what lies between the bodies, and what is remembered. */
inline void tell(World& world, const Shaders& stage,
    const std::shared_ptr<Buffers::VKBuffer>& between, std::array<uint32_t, 3> at)
{
    stage->add_binding("told", { 0, at[0] });
    stage->feed("told", [&world] { return Kakshya::DataVariant(world.told); });
    stage->add_binding("between", { 0, at[1] });
    stage->bind_buffer("between", between);
    stage->add_binding("remembered", { 0, at[2] });
    stage->feed("remembered", [&world] { return Kakshya::DataVariant(world.remembered); });
}

/** @brief Lets a stage know where the hungry are. */
inline void tell_heaps(const Shaders& stage, const std::vector<glm::vec4>& heaps, uint32_t at)
{
    stage->add_binding("hungry", { 0, at });
    stage->feed("hungry", [&heaps] { return Kakshya::DataVariant(heaps); });
}

/** @brief Draws something from where you are. */
inline void show(World& world, const std::shared_ptr<Buffers::RenderProcessor>& draw)
{
    draw->add_binding("told", { 1, 0 });
    draw->feed("told", [&world] { return Kakshya::DataVariant(world.told); });
    draw->set_view_cell(world.you->view(), true, Portal::Graphics::CullMode::NONE);
}

/** @brief The ground: grains that live, eat what is under them, and burn out. */
inline auto make_ground(World& world, const std::shared_ptr<Buffers::VKBuffer>& between,
    const std::vector<glm::vec4>& heaps,
    Portal::Graphics::RenderConfig where)
{
    using Kakshya::GpuDataFormat;
    where.vertex_shader = "grain.vert.spv";
    where.fragment_shader = "grain.frag.spv";
    auto ground = vega.evolve(
        Buffers::RelaxationGridBuffer::GridConfig {
            .width = made.side,
            .height = made.side,
            .rule = { .state = GpuDataFormat::VEC4_F32, .shader = "rule.comp.spv" },
            .emit = { .state = GpuDataFormat::VEC4_F32, .shader = "show.comp.spv" },
        },
        [](uint32_t, uint32_t) {
            return glm::vec4(0.0F, get_uniform_random(0.75, 1.0), 0.0F, 0.0F);
        },
        where);
    tell(world, ground->step_processor(), between, { 2, 3, 4 });
    tell_heaps(ground->step_processor(), heaps, 5);
    tell(world, ground->emit_processor(), between, { 2, 3, 4 });
    // It is drawn as crumbs, and each of them asks the ground where it lies.
    auto draw = ground->get_render_processor();
    draw->add_binding("ground", { 1, 1 });
    draw->bind_buffer("ground", ground);
    draw->set_vertex_range(0, made.side * made.side * made.crumbs);
    show(world, draw);
    return ground;
}

/** @brief The air: it is warmed, rises, and carries one seed for each of its cells. */
inline auto make_air(World& world, const std::shared_ptr<Buffers::VKBuffer>& between,
    const std::shared_ptr<Buffers::VKBuffer>& ground, const std::vector<glm::vec4>& heaps)
{
    auto air = vega.VolumeGridBuffer(Kinesis::Lattice3D { .resolution = made.air,
        .bounds = { .min = { -1.0F, 0.0F, -1.0F }, .max = { 1.0F, 1.0F, 1.0F } } });
    const auto velocity = air->declare_vector("velocity");
    const auto divergence = air->declare_scratch("divergence");
    const auto pressure = air->declare_scalar("pressure");
    const auto warmth = air->declare_scalar("warmth");
    const auto seeds = air->declare_vector("seeds");
    air | Graphics;

    const Kinesis::SpatialField nothing { [](glm::vec3) { return 0.0F; } };
    const Kinesis::VectorField still { [](glm::vec3) { return glm::vec3(0.0F); } };
    air->seed(velocity, still);
    air->seed(pressure, nothing);
    air->seed(warmth, nothing);
    air->seed(seeds, still);

    const auto join = [&](const Shaders& stage) {
        tell(world, stage, between, { 4, 5, 7 });
        stage->add_binding("ground", { 0, 6 });
        stage->bind_buffer("ground", ground);
        tell_heaps(stage, heaps, 8);
    };
    join(air->influx(warmth, {}, "warm.comp.spv"));
    join(air->influx(velocity, {}, "stir.comp.spv"));
    air->setup_flow({
        .velocity = velocity,
        .divergence = divergence,
        .pressure = pressure,
        .time_step = 1.0F / made.a_second,
        .jacobi_iterations = 24,
        .carried = { { warmth, 0.985F } },
        .buoyancy = { { .temperature = warmth, .density = warmth, .temperature_gain = 4.5F } },
    });
    join(create_processor<Buffers::AdvectProcessor>(air, velocity, seeds, "carry.comp.spv"));
    return air;
}

/** @brief The swarm: one point, drawn once for every seed. Each asks the air where it is. */
inline auto make_swarm(World& world, const std::shared_ptr<Buffers::VolumeGridBuffer>& air,
    Portal::Graphics::RenderConfig where)
{
    const auto one = vega.PointCollectionNode(std::vector<PointVertex>(1));
    auto swarm = vega.GeometryBuffer(one) | Graphics;
    auto places = std::make_shared<Buffers::RaymarchProcessor>(
        [air] { return air->read_handle("seeds"); },
        air->get_field_bytes("seeds"), air->get_lattice());
    places->set_processing_token(Buffers::ProcessingToken::GRAPHICS_BACKEND);
    add_processor(places, swarm, Buffers::ProcessingToken::GRAPHICS_BACKEND);

    where.vertex_shader = "seed.vert.spv";
    where.fragment_shader = "grain.frag.spv";
    swarm->setup_rendering(where);
    auto draw = swarm->get_render_processor();
    draw->add_binding("seeds", { 0, 1 });
    draw->set_vertex_range(0, air->get_cell_count() * made.seeds);
    show(world, draw);
    return swarm;
}
