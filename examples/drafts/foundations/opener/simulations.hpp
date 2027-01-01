// Makes the ribbons.abc of the opening page (TAKE=write), and films its programs for a VDB, for that file, and for a mesh (TAKE=vdb, abc, cloth).
// It is the src/user_project.hpp of a project made with Weave. OUT is the film without its ending, MATERIAL the folder of fire.vdb, MESH an .abc with one mesh.
#pragma once
#include "MayaFlux/MayaFlux.hpp"
#include "MayaFlux/SimulationIncludes.hpp"
#include "MayaFlux/IO/Spatial/SpatialSequence.hpp"
#include "MayaFlux/IO/Spatial/SpatialCache.hpp"
#include "MayaFlux/IO/Spatial/MeshSequence.hpp"
#include "MayaFlux/Buffers/Network/RecordedGeometryBuffer.hpp"

void settings() {
    auto& surface = Config::get_global_graphics_config().surface_info;
    surface.format = Core::GraphicsSurfaceInfo::SurfaceFormat::B8G8R8A8_UNORM;
}
const std::string TAKE = std::getenv("TAKE"), OUT = std::getenv("OUT"), MATERIAL = std::getenv("MATERIAL");
uint32_t film = 0;
void record(const std::shared_ptr<Core::Window>& window)
{
    auto io = get_io_manager();
    schedule_sequence({ { 1.5, [io, window] { film = io->capture_window(window, OUT + ".mp4", 60.0); } } }, "film", Vruta::ProcessingToken::FRAME_ACCURATE);
    schedule_sequence({ { 14.0, [io] { io->stop_video_capture(film); } } }, "stop", Vruta::ProcessingToken::FRAME_ACCURATE);
}

// Silk ribbons, each a wave that leaves a moving hand: eight seconds that close on themselves.
void write_ribbons()
{
    IO::SpatialCache cache;
    if (!cache.open(OUT.substr(0, OUT.rfind('/')) + "/ribbons.abc")) { MF_PRINT("{}\n", cache.get_last_error()); return; }
    constexpr float TAU = 6.2831853F;
    constexpr size_t FRAMES = 160, LONG = 620, WIDE = 26;
    const std::array<std::array<glm::vec3, 3>, 5> silks { {
        { glm::vec3(0.93F, 0.07F, 0.16F), glm::vec3(1.0F, 0.72F, 0.12F), glm::vec3(0.45F, 0.0F, 0.12F) },
        { glm::vec3(0.02F, 0.62F, 0.66F), glm::vec3(0.96F, 0.93F, 0.78F), glm::vec3(0.02F, 0.18F, 0.42F) },
        { glm::vec3(1.0F, 0.56F, 0.05F), glm::vec3(0.85F, 0.08F, 0.35F), glm::vec3(1.0F, 0.86F, 0.35F) },
        { glm::vec3(0.72F, 0.10F, 0.62F), glm::vec3(1.0F, 0.62F, 0.55F), glm::vec3(0.22F, 0.05F, 0.45F) },
        { glm::vec3(0.18F, 0.68F, 0.25F), glm::vec3(0.98F, 0.85F, 0.20F), glm::vec3(0.02F, 0.32F, 0.25F) },
    } };
    const auto hand = [&](size_t r, float t) {
        const auto k = static_cast<float>(r);
        const float turn = TAU * t, own = k * TAU / 5.0F;
        const float coil = 0.34F * (1.0F + 0.45F * std::sin(turn + own * 2.0F));
        return glm::vec3(
            0.75F * std::cos(turn + own) + coil * std::cos(turn * 6.0F + own * 3.0F),
            0.55F + 0.22F * std::sin(turn * 2.0F + own) + coil * std::sin(turn * 6.0F + own * 3.0F),
            0.75F * std::sin(turn + own) + 0.25F * std::sin(turn * 3.0F + own));
    };
    const auto at = [&](size_t r, float t, float s) {
        glm::vec3 p = hand(r, t - s * 0.42F);
        const glm::vec3 out(p.x, 0.0F, p.z);
        p += out * (0.9F * s) + glm::vec3(0.0F, -0.95F * s * s - 0.1F * s, 0.0F);
        return p;
    };
    for (size_t frame = 0; frame < FRAMES; ++frame) {
        const float t = static_cast<float>(frame) / static_cast<float>(FRAMES);
        std::vector<glm::vec3> positions; std::vector<glm::vec4> colors; std::vector<float> sizes;
        for (size_t r = 0; r < silks.size(); ++r)
            for (size_t i = 0; i < LONG; ++i) {
                const float s = static_cast<float>(i) / LONG;
                const glm::vec3 here = at(r, t, s);
                const glm::vec3 along = glm::normalize(at(r, t, s + 0.004F) - here);
                const glm::vec3 across = glm::normalize(glm::cross(along, glm::vec3(0.0F, 0.35F, 1.0F)) + glm::vec3(0.0F, 0.0F, 0.25F));
                const float twist = std::sin(s * 14.0F - t * TAU * 3.0F + static_cast<float>(r));
                const glm::vec3 lie = glm::normalize(across + 0.6F * twist * glm::cross(along, across));
                const float shine = 0.55F + 0.45F * std::abs(glm::dot(glm::normalize(glm::cross(along, lie)), glm::normalize(glm::vec3(0.4F, 0.7F, 0.6F))));
                for (size_t w = 0; w < WIDE; ++w) {
                    const float v = (static_cast<float>(w) / (WIDE - 1.0F)) * 2.0F - 1.0F;
                    positions.push_back(here + lie * v * 0.075F * (1.0F - 0.5F * s));
                    // An ikat diamond, its edge feathered as the dyed threads are.
                    const float feather = 0.12F * std::sin(static_cast<float>(w) * 12.9F + std::floor(s * 22.0F) * 4.1F);
                    const float cell = std::abs(std::fmod(s * 22.0F, 1.0F) * 2.0F - 1.0F) + std::abs(v) + feather;
                    const glm::vec3 dye = std::abs(v) > 0.86F ? silks[r][1] : cell < 0.45F ? silks[r][2] : cell < 0.9F ? silks[r][1] : silks[r][0];
                    colors.emplace_back(dye * shine, 1.0F);
                    sizes.push_back(3.2F);
                }
            }
        const std::vector<Kakshya::SpatialAttribute> attributes {
            { .name = "color", .scope = Kakshya::SpatialScope::Varying, .values = Kakshya::DataVariant { std::move(colors) } },
            { .name = "scalar", .scope = Kakshya::SpatialScope::Varying, .values = Kakshya::DataVariant { std::move(sizes) } },
        };
        if (!cache.write("ribbons", { .topology = Portal::Graphics::PrimitiveTopology::POINT_LIST, .positions = positions, .attributes = attributes })) { MF_PRINT("{}\n", cache.get_last_error()); return; }
    }
    cache.close();
    MF_PRINT("written\n");
}

namespace vdb {
void compose() {
    auto window = create_window({
        .title = "Volume",
        .width = 1280,
        .height = 720,
    });

    auto volume = vega.read_volume(MATERIAL + "/fire.vdb");

    auto smoke = std::make_shared<Buffers::RaymarchBuffer>(
                     volume->get_lattice(),
                     [volume] { return volume->read_handle("density"); },
                     volume->get_field_bytes("density"))
        | Graphics;
    smoke->setup_rendering({ .target_window = window });
    smoke->march_processor()->configure({ .absorption = 9.0F, .emission = 6.0F });

    const auto bounds = volume->get_bounds();
    bind_orbit_preset(window, {
        .focal_point = (bounds.min + bounds.max) * 0.5F,
        .initial_distance = glm::length(bounds.max - bounds.min) * 0.8F,
    });

    window->show();
    record(window);
}
}
namespace abc {
void compose() {
    auto window = create_window({
        .title = "Recorded points",
        .width = 1280,
        .height = 720,
    });

    auto frames = IO::SpatialFileFrames::create(OUT.substr(0, OUT.rfind('/')) + "/ribbons.abc");

    auto points = vega.RecordedGeometryBuffer(
                      *frames->max_vertex_count(), frames->topology(),
                      Kinesis::SamplerBounds { .min = glm::vec3(-4.0F), .max = glm::vec3(4.0F) })
        | Graphics;
    points->setup_rendering({ .target_window = window });

    const double end = *frames->time_sampling().time(frames->count() - 1);
    auto& playing = make_persistent(
        create_spatial_reflow(frames, points)
            .course({ .speed = 24.0, .out = end, .edge = Kriya::CourseEdge::Loop })
            .start());

    bind_orbit_preset(window, { .initial_distance = 3.1F });

    window->show();
    record(window);
}
}
namespace cloth {
void compose() {
    auto window = create_window({ .title = "Recorded mesh", .width = 1280, .height = 720 });

    auto frames = IO::MeshFileFrames::create(std::getenv("MESH"));

    auto mesh = std::make_shared<Buffers::MeshBuffer>(Kakshya::MeshData::empty()) | Graphics;
    mesh->setup_rendering({ .target_window = window });

    const double end = *frames->time_sampling().time(frames->count() - 1);
    auto& playing = make_persistent(
        create_mesh_reflow(frames, mesh)
            .course({ .out = end, .edge = Kriya::CourseEdge::Loop })
            .start());

    bind_orbit_preset(window, { .initial_distance = 4.0F });
    window->show();
    std::cout << "frames " << frames->count() << " end " << end << std::endl;
    record(window);
}
}
void compose() {
    if (TAKE == "cloth") cloth::compose();
    if (TAKE == "write") write_ribbons();
    if (TAKE == "vdb") vdb::compose();
    if (TAKE == "abc") abc::compose();
}
