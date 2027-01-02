#pragma once

#include "world.hpp"
#include "MayaFlux/Buffers/AudioCompute/AudioComputeProcessor.hpp"

// One volume of air. The wind is its velocity, and heat, smoke and what burns are carried in it.

using Shaders = std::shared_ptr<Buffers::ShaderProcessor>;

inline void tell(World& world, const Shaders& stage, uint32_t set, uint32_t at)
{
    stage->add_binding("told", { set, at });
    stage->feed("told", [&world] { return Kakshya::DataVariant(world.told); });
}

inline void read(const Shaders& stage, const std::shared_ptr<Buffers::VKBuffer>& burning,
    uint32_t set, uint32_t at)
{
    stage->add_binding("burning", { set, at });
    stage->bind_buffer("burning", burning);
}

/** @brief The air, and what burns in it. Heat drives the wind, and the wind carries the heat. */
inline auto make_air(World& world, const std::shared_ptr<Buffers::VKBuffer>& burning,
    const std::shared_ptr<Buffers::VKBuffer>& wind)
{
    auto air = vega.VolumeGridBuffer(Kinesis::Lattice3D { .resolution = made.air,
        .bounds = { .min = { -1.0F, 0.0F, -1.0F }, .max = { 1.0F, 3.0F, 1.0F } } });
    const auto velocity = air->declare_vector("velocity");
    const auto divergence = air->declare_scratch("divergence");
    const auto pressure = air->declare_scalar("pressure");
    const auto fire = air->declare_vector("fire");
    air | Graphics;

    const Kinesis::VectorField still { [](glm::vec3) { return glm::vec3(0.0F); } };
    air->seed(velocity, still);
    air->seed(pressure, Kinesis::SpatialField { [](glm::vec3) { return 0.0F; } });
    air->seed(fire, still);

    const auto join = [&](const Shaders& stage) {
        tell(world, stage, 0, 4);
        read(stage, burning, 0, 5);
    };
    join(air->influx(velocity, {}, "wind.comp.spv"));
    air->setup_flow({ .velocity = velocity, .divergence = divergence, .pressure = pressure,
        .time_step = 1.0F / made.a_second, .jacobi_iterations = 28, .walls = false });
    auto burns = create_processor<Buffers::AdvectProcessor>(air, velocity, fire, "burn.comp.spv");
    join(burns);
    burns->add_binding("wind", { 0, 6 });
    burns->bind_buffer("wind", wind);
    return air;
}

/** @brief One ear. The fire sounds as it burns where you are. */
inline void hear(World& world, uint32_t side, const std::shared_ptr<Buffers::VKBuffer>& burning,
    const std::shared_ptr<Buffers::VKBuffer>& ground)
{
    auto ear = vega.AudioBuffer();
    auto sings = std::make_shared<Buffers::AudioComputeProcessor>("sing.comp.spv", false);
    auto voices = vega.VKBuffer(made.voices * sizeof(float), Buffers::VKBuffer::Usage::COMPUTE)
        | Graphics;
    tell(world, sings, 0, 1);
    read(sings, burning, 0, 2);
    sings->add_binding("voices", { 0, 3 });
    sings->bind_buffer("voices", voices);
    sings->add_binding("ground", { 0, 6 });
    sings->bind_buffer("ground", ground);
    sings->add_binding("when", { 0, 4 });
    sings->feed("when", [block = 0U]() mutable {
        return Kakshya::DataVariant(
            std::vector { block++, Config::get_sample_rate(), Config::get_buffer_size() }); });
    sings->add_binding("ear", { 0, 5 });
    sings->feed("ear", [&world, side] {
        return Kakshya::DataVariant(std::vector { glm::vec4(world.ears[side], 0.0F) }); });
    ear->get_processing_chain()->set_preferred_token(Buffers::ProcessingToken::AUDIO_PARALLEL);
    ear->get_processing_chain()->add_processor(sings, ear);
    ear | AudioParallel[side]; // it is heard from here on, so this comes last
}

/** @brief You look through all of it at once. */
inline auto make_sight(World& world, const std::shared_ptr<Buffers::VKBuffer>& burning,
    const std::shared_ptr<Buffers::VKBuffer>& ground, Portal::Graphics::RenderConfig where)
{
    const std::vector<Kakshya::MeshVertex> wide {
        { { -1, -1, 0 } }, { { 3, -1, 0 } }, { { -1, 3, 0 } }
    };
    const std::vector<uint32_t> one { 0, 1, 2 };
    where.vertex_shader = "whole.vert.spv";
    where.fragment_shader = "sight.frag.spv";
    auto sight = vega.mint(StructureConfig::Object {
        .mesh = Kakshya::MeshData::from_vertices(wide, one), .render = where });
    auto draw = sight->get_render_processor();
    tell(world, draw, 1, 0);
    read(draw, burning, 1, 1);
    draw->add_binding("ground", { 1, 2 });
    draw->bind_buffer("ground", ground);
    draw->disable_depth_test();
    return sight;
}
