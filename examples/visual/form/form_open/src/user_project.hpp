#pragma once

#include "MayaFlux/MayaFlux.hpp"
#include "MayaFlux/SimulationIncludes.hpp"
#include "MayaFlux/Kinesis/MatrixTransforms.hpp"
#include "MayaFlux/Kinesis/Stochastic/Directions.hpp"
#include "MayaFlux/Kinesis/Stochastic/Sequences.hpp"

/** A garden made from functions: a leaf is a function, a plant is a rule that calls itself, a garden is a list of places. */

void settings()
{
}

// The numbers that shape the garden

constexpr float stem_length = 0.9F;
constexpr float child_scale = 0.68F; ///< each level of a plant is this much smaller
constexpr float child_lean = 0.5F; ///< how far a child leans out from its parent, in radians
constexpr float level_twist = 0.7F; ///< how far each level is turned from the one below, in radians

constexpr int plant_count = 20;
constexpr int cluster_count = 5;
constexpr float ring_radius = 2.4F; ///< how far the smaller plants stand from the big one
constexpr float ring_spread = 2.0F;
constexpr glm::vec2 small_plant_size { 1.2F, 1.9F };
constexpr glm::vec2 big_plant_size { 2.6F, 3.2F };

constexpr uint32_t blade_count = 6800;
constexpr float garden_radius = 14.0F; ///< garden.frag fades the ground out from 10 to 15
constexpr float blade_lean = 0.3F;
constexpr glm::vec2 blade_height { 0.15F, 0.38F };

constexpr float gust_rate = 0.24F; ///< gusts a second
constexpr glm::vec2 gust_drift { 0.02F, 0.015F }; ///< how the gust lags across the ground, per unit of x and of z

constexpr float shade_with_height = 0.08F;
constexpr float shade_by_chance = 0.5F;
constexpr float base_brightness = 0.5F;
constexpr float brightness_with_height = 0.06F;
constexpr float max_brightness = 1.1F;

constexpr float frame = 1.0F / 60.0F;

const glm::vec3 up_axis { 0.0F, 1.0F, 0.0F };
const glm::vec3 out_axis { 1.0F, 0.0F, 0.0F };
const glm::vec3 wind_axis { 0.0F, 0.0F, 1.0F };

/** A surface: u and v run from 0 to 1, and the function says where that point is. */
using Surface = std::function<glm::vec3(float, float)>;

/** One kind of thing: its shape, its growth rule and its look. */
struct Species {
    Surface surface;
    glm::uvec2 cells; ///< cuts across and up
    int depth; ///< how many times the rule repeats
    int fan; ///< children per copy
    glm::vec3 colour; ///< colour at the base
    glm::vec3 alt; ///< colour it shades toward higher up
    float sway;
    bool glass;
};

/** The seven kinds, in the order the table below lists them. */
enum Kind : size_t { Pink, Needles, Gold, Fern, Umbrella, Grass, Stems, KindCount };
constexpr size_t plant_kinds = Grass; ///< the kinds before Grass are plants

// The shapes

/** A leaf one unit long, growing up the y axis. */
Surface leaf(float width, float curl)
{
    return [=](float u, float v) {
        const float across = 2.0F * u - 1.0F;
        const float widest_low = std::sin(glm::pi<float>() * std::pow(v, 0.75F)); // widest low down, a point at the tip
        return glm::vec3(width * widest_low * across, v, curl * v * v); // v is the height, and the tip leans over
    };
}

/** A dome: v runs from the top to the rim, u goes round. */
Surface dome()
{
    constexpr float radius = 0.5F;
    constexpr float height = 0.35F;
    return [=](float u, float v) {
        const float rim = radius * std::sin(glm::half_pi<float>() * v); // distance from the axis, 0 at the top
        const float round = glm::two_pi<float>() * u;
        return glm::vec3(rim * std::cos(round), height * std::cos(glm::half_pi<float>() * v), rim * std::sin(round));
    };
}

/** A blade of grass: a strip that narrows to a point and leans over. */
Surface blade()
{
    constexpr float width = 0.05F;
    constexpr float lean = 0.3F;
    return [=](float u, float v) { return glm::vec3(width * (1.0F - v) * (2.0F * u - 1.0F), v, lean * v * v); };
}

/** A stem: a cone stem_length long, 0.04 wide at the foot and 0.02 at the top. */
Surface stem()
{
    constexpr float foot = 0.04F;
    constexpr float top = 0.02F;
    return [=](float u, float v) {
        const float radius = foot - (foot - top) * v;
        const float round = glm::two_pi<float>() * u;
        return glm::vec3(radius * std::cos(round), stem_length * v, radius * std::sin(round));
    };
}

// The colours

const glm::vec3 pink { 1.0F, 0.35F, 0.55F };
const glm::vec3 apricot { 1.0F, 0.65F, 0.3F };
const glm::vec3 mint { 0.3F, 0.95F, 0.6F };
const glm::vec3 lime { 0.8F, 1.0F, 0.3F };
const glm::vec3 gold { 1.0F, 0.75F, 0.2F };
const glm::vec3 rust { 1.0F, 0.4F, 0.2F };
const glm::vec3 cyan { 0.1F, 0.8F, 1.0F };
const glm::vec3 lilac { 0.6F, 0.5F, 1.0F };
const glm::vec3 violet { 0.65F, 0.2F, 1.0F };
const glm::vec3 moss { 0.08F, 0.45F, 0.1F };
const glm::vec3 spring { 0.55F, 0.8F, 0.2F };
const glm::vec3 stalk { 0.25F, 0.4F, 0.15F };
const glm::vec3 bark { 0.45F, 0.3F, 0.15F };

/** The seven kinds: five plants, then grass, then stems. */
std::array<Species, KindCount> make_species()
{
    constexpr float plant_sway = 0.1F;
    constexpr float grass_sway = 0.3F;
    return { {
        { .surface = leaf(0.30F, 0.2F), .cells = { 8, 8 }, .depth = 4, .fan = 3, .colour = pink, .alt = apricot, .sway = plant_sway, .glass = false },
        { .surface = leaf(0.10F, 0.5F), .cells = { 8, 8 }, .depth = 5, .fan = 2, .colour = mint, .alt = lime, .sway = plant_sway, .glass = false },
        { .surface = leaf(0.55F, 0.0F), .cells = { 8, 8 }, .depth = 3, .fan = 3, .colour = gold, .alt = rust, .sway = plant_sway, .glass = false },
        { .surface = leaf(0.07F, 0.9F), .cells = { 8, 8 }, .depth = 6, .fan = 2, .colour = cyan, .alt = lilac, .sway = plant_sway, .glass = true },
        { .surface = dome(), .cells = { 12, 8 }, .depth = 4, .fan = 2, .colour = violet, .alt = rust, .sway = plant_sway, .glass = true },
        { .surface = blade(), .cells = { 1, 4 }, .depth = 0, .fan = 0, .colour = moss, .alt = spring, .sway = grass_sway, .glass = false },
        { .surface = stem(), .cells = { 5, 1 }, .depth = 0, .fan = 0, .colour = stalk, .alt = bark, .sway = plant_sway, .glass = false },
    } };
}

// The places

/** The next value in a fixed sequence, so every run grows the same garden. Call it once per statement, so every compiler hands out the values in the same order. */
float unit(float lo = 0.0F, float hi = 1.0F)
{
    static uint32_t n = 0;
    return lo + (hi - lo) * Kinesis::Stochastic::hashed_unit(n++);
}

/** Where child k of a copy stands: from the tip, spread round the stem and leaning out. */
glm::mat4 child(const glm::mat4& tip, const Species& s, int k, int level)
{
    const float spread = glm::two_pi<float>() * k / s.fan + level_twist * level;
    const glm::quat turn = glm::angleAxis(spread, up_axis) * glm::angleAxis(child_lean, out_axis);
    return tip * Kinesis::compose_transform({}, turn, glm::vec3(child_scale));
}

/** Grow a plant by calling itself: a stem, a leaf on its tip, then children from the tip. */
void grow(std::vector<glm::mat4>& leaves, std::vector<glm::mat4>& stem_places, const Species& s, const glm::mat4& at, int level)
{
    const glm::mat4 tip = glm::translate(at, { 0.0F, stem_length, 0.0F });
    leaves.push_back(tip);
    stem_places.push_back(at);
    for (int k = 0; level < s.depth && k < s.fan; ++k) {
        grow(leaves, stem_places, s, child(tip, s, k, level), level + 1);
    }
}

/** Twenty plants in five clusters. Each cluster has one big plant at its centre and three smaller ones round it. */
void plant_clusters(const std::array<Species, KindCount>& species, std::array<std::vector<glm::mat4>, KindCount>& mats)
{
    const std::array<glm::vec2, cluster_count> centres { { { -7.0F, -3.0F }, { -1.0F, -8.0F }, { 6.0F, -4.0F }, { 3.0F, 4.5F }, { -6.0F, 5.5F } } }; // placed unevenly
    for (int plant = 0; plant < plant_count; ++plant) {
        const int cluster = plant % cluster_count;
        const int rank = plant / cluster_count; // rank 0 is the big one
        const bool big = rank == 0;
        const float facing = unit(0.0F, glm::two_pi<float>());
        const float away = big ? 0.0F : ring_radius + ring_spread * unit();
        const glm::vec2 at = centres[cluster] + away * glm::vec2(std::cos(facing), std::sin(facing));
        const float size = big ? unit(big_plant_size.x, big_plant_size.y) : unit(small_plant_size.x, small_plant_size.y);
        const size_t kind = (cluster + rank) % plant_kinds;
        grow(mats[kind], mats[Stems], species[kind], Kinesis::compose_transform({ at.x, 0.0F, at.y }, glm::angleAxis(facing, up_axis), glm::vec3(size)), 0);
    }
}

/** Grass: blade_count blades spread evenly over a disk of garden_radius. */
void grass_field(std::vector<glm::mat4>& blades)
{
    for (uint32_t i = 0; i < blade_count; ++i) {
        const glm::vec2 p = garden_radius * Kinesis::Stochastic::square_to_disk(Kinesis::Stochastic::hammersley_point(i, blade_count));
        const float facing = unit(0.0F, glm::two_pi<float>());
        const float lean = unit(0.0F, blade_lean);
        const float height = unit(blade_height.x, blade_height.y);
        const glm::quat turn = glm::angleAxis(facing, up_axis) * glm::angleAxis(lean, out_axis);
        blades.push_back(Kinesis::compose_transform({ p.x, 0.0F, p.y }, turn, { 1.0F, height, 1.0F }));
    }
}

// Making them

/** Make every copy of one kind in a single call. */
std::shared_ptr<Nodes::Network::InstanceNetwork> make_kind(const std::shared_ptr<Core::Window>& window, const Species& s, const std::vector<glm::mat4>& mats)
{
    auto group = vega.mint(StructureConfig::Instances {
        .prototype_mesh = Kinesis::generate_parametric_surface(s.surface, s.cells.x, s.cells.y),
        .transforms = mats,
        .render = { .target_window = window, .fragment_shader = s.glass ? "glass.frag" : "garden.frag" },
    });
    group->get_render_processor()->set_transparent(s.glass);
    return group->get_network();
}

/** How far a copy leans at a moment: more the higher it is, and the phase drifts across the ground so a gust crosses the garden. */
float lean(float sway, const glm::mat4& base, float seconds)
{
    const glm::vec3 at(base[3]);
    const float phase = gust_rate * seconds + gust_drift.x * at.x + gust_drift.y * at.z;
    return sway * (1.0F + at.y) * std::sin(glm::two_pi<float>() * phase);
}

/** Give every copy its colour and brightness, and a rule that runs each frame to move it in the wind. */
void dress(const std::shared_ptr<Nodes::Network::InstanceNetwork>& net, const Species& s, const std::vector<glm::mat4>& mats, const std::shared_ptr<float>& clock)
{
    auto field = net->create_operator<Nodes::Network::InstanceFieldOperator>();
    for (uint32_t i = 0; i < mats.size(); ++i) {
        const glm::mat4 base = mats[i];
        const glm::vec3 at(base[3]);
        const glm::vec3 foot(at.x, 0.0F, at.z); // the point on the ground below it
        const float sway = s.sway;
        const float shade = glm::clamp(shade_with_height * at.y + shade_by_chance * unit(), 0.0F, 1.0F);
        net->get_slot(i).tint = glm::mix(s.colour, s.alt, shade); // shades with height
        net->get_slot(i).scalar = std::min(base_brightness + brightness_with_height * at.y, max_brightness); // higher is brighter
        field->bind_transform(i, [=](const glm::mat4&) {
            return Kinesis::pivot_transform(foot, foot, glm::angleAxis(lean(sway, base, *clock), wind_axis)) * base; // turn about the foot
        });
    }
}

void compose()
{
    auto window = create_window({ "Garden", 1920, 1080 });

    const auto species = make_species();
    std::array<std::vector<glm::mat4>, KindCount> mats; // one matrix for every copy of each kind
    plant_clusters(species, mats);
    grass_field(mats[Grass]);

    auto clock = std::make_shared<float>(0.0F); // seconds
    schedule_metro(frame, [clock] { *clock += frame; }, "clock", Vruta::ProcessingToken::FRAME_ACCURATE);
    for (size_t k = 0; k < KindCount; ++k) {
        dress(make_kind(window, species[k], mats[k]), species[k], mats[k], clock);
    }

    bind_orbit_preset(window, { .focal_point = { 0.0F, 1.5F, 0.0F }, .initial_distance = 22.0F, .initial_elevation = 0.95F }, {}, "garden");
    for (const auto& buffer : window->get_rendering_buffers()) {
        buffer->get_render_processor()->set_cull_mode(Portal::Graphics::CullMode::NONE); // after the orbit preset, which sets its own
    }
    window->show();
}
