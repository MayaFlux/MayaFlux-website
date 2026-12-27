#pragma once

#include "MayaFlux/MayaFlux.hpp"
#include "MayaFlux/SimulationIncludes.hpp"
#include "MayaFlux/Nodes/Network/Operators/MeshTransformOperator.hpp"

/** Jelly. Many lumps, each its own mesh, that gather into one body and come apart again. */

void settings()
{
}

namespace MayaFlux::Fields {
using namespace MayaFlux::ShaderCompat;

/** The wobble of jelly, run on the graphics card over every vertex of every lump. a.x is how excited the jelly is. */
const auto wobble = MF_FIELD_P(wobble, [](vec3 p, float t, vec4 a) -> vec3 {
    const float calm_ripple = 0.12f;
    const float excited_ripple = 0.4f;
    const float squash_rate = 2.2f;
    const float squash_depth = 0.1f;
    float d = max(length(p), 0.001f);
    float lobes = sin(p.x * 2.9f + t * 1.7f) * sin(p.y * 2.3f - t * 1.3f) * sin(p.z * 3.1f + t * 1.1f);
    float squash = sin(t * squash_rate);
    return (p / d) * (lobes * (calm_ripple + excited_ripple * a.x)) + vec3(p.x, 0.0f - p.y, p.z) * (squash_depth * squash * (0.5f + a.x));
});

/** A light from above and to one side, worked out from where each vertex lies on its lump, with a highlight and a slow drift across the surface. */
const auto sheen = MF_FIELD_T(sheen, [](vec3 p, float t) -> vec3 {
    const vec3 light = vec3(0.45f, 0.8f, 0.4f);
    const float ambient = 0.55f;
    const float diffuse = 0.35f;
    const float drift = 0.12f;
    const float highlight = 1.1f;
    float d = max(length(p), 0.001f);
    float facing = dot(p / d, light);
    float s = max(facing, 0.0f);
    float v = ambient + diffuse * facing + drift * sin(p.x * 2.0f + p.y * 1.7f - t * 1.4f) + highlight * s * s * s * s * s * s;
    return vec3(v, v, v);
});
}

// How the jelly is built

/** @brief How many there are and how finely each is cut. */
constexpr struct {
    int clusters = 6;
    int lumps = 8; ///< in each cluster
    int drops = 2; ///< circling each lump
    glm::uvec2 lump_cells { 40, 28 }; ///< cuts round and up
    uint32_t picture_size = 1024; ///< the largest side a picture keeps in the table
} crowd;

// How it moves

/** @brief How the clusters drift. */
constexpr struct {
    float radius = 8.0F; ///< how far apart the clusters drift
    float rise = 3.0F;
    float drift = 0.05F; ///< turns of the ring a second, in radians
    float bob = 0.11F;
    float phase = 3.0F; ///< how far apart the clusters' bobbing starts
    float swell = 1.6F; ///< how much bigger a cluster grows when everything is together
} ring;

/** @brief The size and wander of a lump. */
constexpr struct {
    glm::vec2 size { 1.0F, 1.6F };
    glm::vec2 reach { 2.4F, 4.0F }; ///< how far a lump wanders from its cluster
    glm::vec3 wander { 0.31F, 0.27F, 0.23F }; ///< how fast it wanders along each axis
    float apart_size = 0.8F; ///< a lump's size apart, and how much it grows together
    float together_growth = 0.7F;
    float pulse = 0.08F;
    float pulse_rate = 1.9F;
} blob;

/** @brief The drops circling each lump. */
constexpr struct {
    float orbit = 1.7F;
    float speed = 0.6F; ///< and each further drop a little faster
    float speed_step = 0.2F;
    float lift = 0.6F;
    float lift_rate = 1.3F;
    float size_together = 0.1F;
    float size_apart = 0.3F;
} droplet;

/** @brief How the jelly moves each frame. */
constexpr struct {
    float settle = 0.02F; ///< how much of the way the jelly moves toward what it wants each frame
    float stir = 0.08F;
    float frame = 1.0F / 60.0F;
} motion;

/** How together the lumps and the clusters want to be at each step of the score: 0 apart, 1 one body. */
const std::vector<glm::vec2> score { { 0, 0 }, { 1, 0 }, { 1, 1 }, { 1, 0 }, { 0, 0 } };
const std::vector<double> score_gaps { 7.0, 6.0, 8.0, 6.0, 7.0 }; ///< seconds each step lasts

/** Every picture in a folder, in one table. */
std::shared_ptr<Buffers::LayerTable> load_pictures(const std::string& folder)
{
    std::vector<std::string> files;
    for (const auto& entry : std::filesystem::directory_iterator(folder)) {
        files.push_back(entry.path().string());
    }
    std::sort(files.begin(), files.end());

    IO::ImageDecodeOptions photograph; // four channels by default
    photograph.encoding = IO::ColorEncoding::Srgb; // how a photograph or a scan is stored
    std::vector<Buffers::LayerTable::Entry> entries;
    for (const auto& file : files) {
        if (auto image = IO::ImageReader::load_texture(file, photograph)) {
            entries.push_back({ { image }, {} });
        }
    }
    auto table = Buffers::LayerTable::create(entries, crowd.picture_size);
    for (const auto& entry : entries) {
        Portal::Graphics::get_texture_manager().release_image(entry.first.front());
    }
    return table;
}

/** The next value in a fixed sequence, so every run is the same. Call it once per statement, so every compiler hands out the values in the same order. */
float unit(float lo = 0.0F, float hi = 1.0F)
{
    static uint32_t n = 0;
    return lo + (hi - lo) * Kinesis::Stochastic::hashed_unit(n++);
}

/** One of count surfaces, by chance. */
uint32_t pick(uint32_t count)
{
    const uint32_t chosen = unit(0.0F, count);
    return chosen % count;
}

/** A lump: a sphere whose radius wanders with the angle, a different one for each seed. */
Kakshya::MeshData lump(float seed)
{
    return Kinesis::generate_parametric_surface([seed](float u, float v) {
        const float theta = u * glm::two_pi<float>();
        const float phi = v * glm::pi<float>();
        const float radius = 1.0F + 0.13F * std::sin(2.0F * theta + 2.0F * phi + seed) + 0.08F * std::sin(3.0F * phi - 2.0F * theta + 2.0F * seed) + 0.04F * std::sin(5.0F * theta + 3.0F * seed);
        return radius * glm::vec3(std::sin(phi) * std::cos(theta), std::cos(phi), std::sin(phi) * std::sin(theta));
    },
        crowd.lump_cells.x, crowd.lump_cells.y);
}

/** How together the lumps are: 0 apart, 1 one body. Lumps gather into clusters, clusters into the whole. */
struct Gather {
    float lumps { 0.0F };
    float clusters { 0.0F };
    float want_lumps { 0.0F };
    float want_clusters { 0.0F };
    float stir { 0.0F }; ///< how fast things are changing, for the wobble
};

/** The slots of every piece, so their surfaces can be changed together. */
struct Pieces {
    std::vector<uint32_t> clusters;
    std::vector<uint32_t> lumps;
    std::vector<uint32_t> drops;
};

/** Who shares a surface: each lump its own, each cluster one, or everything one. */
enum class Dress { Own, Cluster, Whole };

/** Hand out new surfaces. A lump's droplets always wear its surface. */
void dress(Nodes::Network::MeshNetwork& net, const Pieces& pieces, uint32_t surfaces, Dress mode)
{
    std::vector<uint32_t> cluster_surface(pieces.clusters.size());
    for (auto& surface : cluster_surface) {
        surface = pick(surfaces);
    }
    const uint32_t whole_surface = pick(surfaces);
    for (size_t i = 0; i < pieces.lumps.size(); ++i) {
        uint32_t surface = 0;
        if (mode == Dress::Whole) {
            surface = whole_surface;
        } else if (mode == Dress::Cluster) {
            surface = cluster_surface[i / crowd.lumps];
        } else {
            surface = pick(surfaces);
        }
        net.set_slot_entry(pieces.lumps[i], surface);
        for (size_t d = 0; d < crowd.drops; ++d) {
            net.set_slot_entry(pieces.drops[crowd.drops * i + d], surface);
        }
    }
}

void compose()
{
    auto window = create_window({ "Jelly", 1920, 1080 });
    window->show();

    auto table = load_pictures("data/textures");
    if (!table) {
        return;
    }
    const uint32_t surfaces = table->entry_count();

    auto net = vega.MeshNetwork() | Graphics;
    net->set_layer_table(table);

    const auto whole = net->add_slot("whole", nullptr);
    Pieces pieces;
    auto gather = std::make_shared<Gather>();
    auto transforms = net->create_operator<Nodes::Network::MeshTransformOperator>();

    for (int c = 0; c < crowd.clusters; ++c) {
        const auto cluster = net->add_slot("cluster", nullptr, whole);
        pieces.clusters.push_back(cluster);
        const float angle = glm::two_pi<float>() * c / crowd.clusters;
        const float rise = unit(-1.0F, 1.0F);
        transforms->bind(cluster, [gather, angle, rise](float t) {
            const glm::vec3 apart(ring.radius * std::cos(angle + ring.drift * t), ring.rise * std::sin(ring.bob * t + rise * ring.phase), ring.radius * std::sin(angle + ring.drift * t));
            return glm::translate(glm::mat4(1.0F), (1.0F - gather->clusters) * apart) * glm::scale(glm::mat4(1.0F), glm::vec3(1.0F + ring.swell * gather->clusters));
        });

        for (int l = 0; l < crowd.lumps; ++l) {
            auto node = vega.MeshWriterNode();
            node->set_mesh(lump(unit(0.0F, glm::two_pi<float>())));
            const auto slot = net->add_slot("lump", node, cluster);
            pieces.lumps.push_back(slot);
            const float size = unit(blob.size.x, blob.size.y);
            const float phase_x = unit(0.0F, glm::two_pi<float>());
            const float phase_y = unit(0.0F, glm::two_pi<float>());
            const float phase_z = unit(0.0F, glm::two_pi<float>());
            const glm::vec3 phase(phase_x, phase_y, phase_z);
            const float reach = unit(blob.reach.x, blob.reach.y);
            transforms->bind(slot, [gather, size, phase, reach](float t) {
                const glm::vec3 wander = glm::sin(blob.wander * t + phase);
                const float body = size * (blob.apart_size + blob.together_growth * gather->lumps) * (1.0F + blob.pulse * std::sin(blob.pulse_rate * t + phase.x));
                return glm::translate(glm::mat4(1.0F), (1.0F - gather->lumps) * reach * wander) * glm::scale(glm::mat4(1.0F), glm::vec3(body));
            });

            for (int d = 0; d < crowd.drops; ++d) {
                auto bead = vega.MeshWriterNode();
                bead->set_mesh(lump(unit(0.0F, glm::two_pi<float>())));
                const auto drop = net->add_slot("drop", bead, slot);
                pieces.drops.push_back(drop);
                const float turn = unit(0.0F, glm::two_pi<float>());
                const float speed = droplet.speed + droplet.speed_step * d;
                transforms->bind(drop, [gather, turn, speed](float t) {
                    const float a = turn + speed * t;
                    const float out = 1.0F - gather->lumps;
                    const glm::vec3 orbit(std::cos(a), droplet.lift * std::sin(droplet.lift_rate * a), std::sin(a));
                    return glm::translate(glm::mat4(1.0F), droplet.orbit * out * orbit) * glm::scale(glm::mat4(1.0F), glm::vec3(droplet.size_together + droplet.size_apart * out));
                });
            }
        }
    }

    auto gpu = net->get_operator_chain()->emplace<Nodes::Network::GpuFieldOperator>(
        Kakshya::VertexLayout::for_meshes(sizeof(Kakshya::MeshVertex)));
    gpu->bind(Nodes::Network::FieldTarget::POSITION, Fields::wobble);
    gpu->bind(Nodes::Network::FieldTarget::COLOR, Fields::sheen);

    auto jelly = vega.mint(StructureConfig::Model { .network = net, .render = { .target_window = window } });

    dress(*net, pieces, surfaces, Dress::Own);

    schedule_metro(motion.frame, [gather, gpu] {
        const float before = gather->lumps + gather->clusters;
        gather->lumps += motion.settle * (gather->want_lumps - gather->lumps);
        gather->clusters += motion.settle * (gather->want_clusters - gather->clusters);
        const float change_per_second = std::abs(gather->lumps + gather->clusters - before) / motion.frame;
        gather->stir += motion.stir * (change_per_second - gather->stir);
        gpu->set({ .params = glm::vec4(gather->stir, 0.0F, 0.0F, 0.0F) }); }, "settle", Vruta::ProcessingToken::FRAME_ACCURATE);

    schedule_pattern(Kriya::recurring(score), [gather, net, pieces, surfaces](const glm::vec2& want) {
            gather->want_lumps = want.x;
            gather->want_clusters = want.y;
            const Dress mode = want.y > 0.5F ? Dress::Whole : want.x > 0.5F ? Dress::Cluster : Dress::Own;
            dress(*net, pieces, surfaces, mode); },
        score_gaps, "gather", Vruta::ProcessingToken::FRAME_ACCURATE);

    jelly->get_render_processor()->set_view_transform(Kinesis::look_at_perspective({ 0.0F, 4.0F, 19.0F }, { 0.0F, 0.0F, 0.0F }, glm::radians(45.0F), 16.0F / 9.0F, 0.1F, 200.0F));
}
