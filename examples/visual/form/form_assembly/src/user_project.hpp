#pragma once

#include "MayaFlux/MayaFlux.hpp"
#include "MayaFlux/SimulationIncludes.hpp"

/**
 * Six bodies of points: two lumpy cells, three wandering vines and a ruffled sheet. A weak pull brings them together,
 * and where points touch they bond, so the bodies stick, tug and deform one another. No lines are shown; the links are felt in the motion.
 */

void settings()
{
}

namespace MayaFlux::Fields {
using namespace MayaFlux::ShaderCompat;

/** A slow boil in world space: it bends every body a little differently, wherever it happens to be. */
const auto boil = MF_FIELD_T(boil, [](vec3 p, float t) -> vec3 {
    const float scale = 0.45f;
    const float strength = 0.12f;
    vec3 q = p * scale;
    return vec3(sin(q.y + t * 0.7f) + cos(q.z - t * 0.5f), sin(q.z + t * 0.6f) + cos(q.x - t * 0.4f), sin(q.x - t * 0.8f) + cos(q.y + t * 0.5f)) * strength;
});
}

// The room and how things move in it

/** @brief The box the bodies live in and how they bond. */
constexpr struct {
    float room = 16.0F; ///< the bodies live in a box from -room to room
    float pull = 1.2F; ///< the weak pull toward the middle
    float grid = 0.33F; ///< the grid the graphics card sorts points into
    float touching = 0.12F; ///< closer than this, two points bond
} world;

// The colours, one pair per body, from one end to the other

const glm::vec3 orange { 1.0F, 0.55F, 0.2F };
const glm::vec3 cream { 1.0F, 0.9F, 0.5F };
const glm::vec3 blue { 0.2F, 0.6F, 1.0F };
const glm::vec3 ice { 0.7F, 0.9F, 1.0F };
const glm::vec3 rose { 1.0F, 0.25F, 0.5F };
const glm::vec3 amber { 1.0F, 0.8F, 0.3F };
const glm::vec3 green { 0.4F, 1.0F, 0.6F };
const glm::vec3 azure { 0.2F, 0.5F, 1.0F };
const glm::vec3 yellow { 1.0F, 0.9F, 0.4F };
const glm::vec3 scarlet { 1.0F, 0.3F, 0.2F };
const glm::vec3 lavender { 0.7F, 0.4F, 1.0F };
const glm::vec3 blush { 1.0F, 0.6F, 0.8F };

/** The next value in a fixed sequence, so every run is the same. Call it once per statement, so every compiler hands out the values in the same order. */
float unit(float lo = 0.0F, float hi = 1.0F)
{
    static uint32_t n = 0;
    return lo + (hi - lo) * Kinesis::Stochastic::hashed_unit(n++);
}

/** A small random push in any direction. */
glm::vec3 jitter()
{
    return { unit(-1.0F, 1.0F), unit(-1.0F, 1.0F), unit(-1.0F, 1.0F) };
}

/** A shape: two numbers in [0, 1] give a place in space. */
using Shape = std::function<glm::vec3(float, float)>;

/** A lumpy cell: a sphere whose radius wobbles with angle and height. */
glm::vec3 amoeba(float u, float v)
{
    constexpr float radius = 3.0F;
    const float height = 2.0F * v - 1.0F;
    const float ring = std::sqrt(1.0F - height * height);
    const float round = glm::two_pi<float>() * u;
    const float lumps = 1.0F + 0.3F * std::sin(3.0F * round + 2.0F * height) + 0.2F * std::sin(5.0F * height + 1.7F * round);
    const float roughness = 1.0F - 0.2F * unit();
    return radius * lumps * roughness * glm::vec3(ring * std::cos(round), height, ring * std::sin(round));
}

/** A wandering curve that swells and thins. stretch and shift make each vine different. */
Shape vine(float stretch, float shift)
{
    return [=](float u, float) {
        const float thickness = 0.1F + 0.4F * std::pow(std::sin(11.0F * u + shift), 2.0F);
        const glm::vec3 path(
            5.0F * std::sin(3.0F * stretch * u + shift) + 2.5F * std::sin(7.3F * stretch * u + 1.1F),
            18.0F * (u - 0.5F) + 2.0F * std::sin(5.0F * stretch * u),
            4.0F * std::cos(2.6F * stretch * u) + 1.8F * std::sin(9.0F * stretch * u + shift));
        return path + thickness * jitter();
    };
}

/** A ruffled sheet: a disc with five lobes, folded by two waves. */
glm::vec3 membrane(float u, float v)
{
    constexpr float radius = 7.0F;
    const float round = glm::two_pi<float>() * u;
    const float r = radius * std::sqrt(v) * (1.0F + 0.25F * std::sin(5.0F * round));
    const float x = r * std::cos(round);
    const float z = r * std::sin(round);
    return { x, 1.8F * std::sin(0.9F * x) + 1.2F * std::sin(1.7F * z + 2.0F * round), z };
}

/** One body: its shape and where it starts, how many points and how fuzzy, its colours from one end to the other, how big each point is, and how heavy the body is. */
struct Body {
    Shape shape;
    glm::vec3 at;
    size_t points;
    float fuzz;
    glm::vec3 from;
    glm::vec3 to;
    float point_size;
    float mass;
};

/** Points scattered over a body's shape, tilted at random, tinted from one colour to the other along the first number. */
std::vector<Kakshya::PointVertex> scatter(const Body& body)
{
    const float tilt_angle = unit(0.0F, glm::two_pi<float>());
    const glm::vec3 tilt_axis = glm::normalize(jitter());
    const glm::quat tilt = glm::angleAxis(tilt_angle, tilt_axis);
    std::vector<Kakshya::PointVertex> out(body.points);
    for (auto& p : out) {
        const float u = unit();
        const float v = unit();
        const glm::vec3 on_shape = body.shape(u, v);
        const glm::vec3 fuzz = body.fuzz * jitter();
        const float shade = unit(0.8F, 1.1F);
        const float size = body.point_size * unit(0.7F, 1.3F);
        p = { .position = body.at + tilt * on_shape + fuzz, .color = glm::vec4(glm::mix(body.from, body.to, u) * shade, 1.0F), .size = size };
    }
    return out;
}

void compose()
{
    auto window = create_window({ "Assembly", 1920, 1080 });
    auto particles = vega.ParticleNetwork(0, glm::vec3(-world.room), glm::vec3(world.room)) | Graphics;
    auto physics = particles->create_operator<Nodes::Network::PhysicsOperator>();
    physics->set({ .gravity = glm::vec3(0.0F), .drag = 0.15F, .interaction_radius = 0.2F, .turbulence = 0.05F,
        .bounds = Kinesis::SamplerBounds { glm::vec3(-world.room), glm::vec3(world.room) }, .bounds_mode = Nodes::Network::PhysicsOperator::BoundsMode::BOUNCE,
        .bond_stiffness = 3.0F, .bond_rest_length = 0.1F, .bonds_enabled = true });
    physics->add_force_field(Kinesis::ForceFields::point_attractor(glm::vec3(0.0F), world.pull));

    const std::array<Body, 6> bodies { {
        { .shape = amoeba, .at = { -7, 2, 0 }, .points = 9000, .fuzz = 0.05F, .from = orange, .to = cream, .point_size = 4.0F, .mass = 3.0F },
        { .shape = amoeba, .at = { 8, -3, 4 }, .points = 9000, .fuzz = 0.05F, .from = blue, .to = ice, .point_size = 4.0F, .mass = 3.0F },
        { .shape = vine(1.0F, 0.3F), .at = { 1, 0, -5 }, .points = 5000, .fuzz = 0.0F, .from = rose, .to = amber, .point_size = 3.5F, .mass = 1.0F },
        { .shape = vine(1.4F, 2.1F), .at = { 0, 5, 5 }, .points = 5000, .fuzz = 0.0F, .from = green, .to = azure, .point_size = 3.5F, .mass = 1.0F },
        { .shape = vine(0.8F, 4.0F), .at = { 6, 6, -4 }, .points = 4000, .fuzz = 0.0F, .from = yellow, .to = scarlet, .point_size = 3.5F, .mass = 1.0F },
        { .shape = membrane, .at = { -2, -6, 0 }, .points = 8000, .fuzz = 0.05F, .from = lavender, .to = blush, .point_size = 3.0F, .mass = 1.5F },
    } };
    for (const auto& body : bodies) {
        physics->add_collection(scatter(body), body.mass);
    }

    // the graphics card finds touching points, across bodies too, and hands them back as bonds
    auto field = particles->get_operator_chain()->emplace<Nodes::Network::GpuFieldOperator>(Kakshya::VertexLayout::for_points(),
        Nodes::Network::SpatialFieldConfig { .cell_size = world.grid, .absorb_radius = world.touching, .cosmetic_swallow = false, .cross_cluster = true });
    field->bind(Nodes::Network::FieldTarget::POSITION, Fields::boil); // every point is moved by the boil on the card

    auto geometry = vega.NetworkGeometryBuffer(particles) | Graphics;
    geometry->setup_rendering({ .target_window = window });
    bind_orbit_preset(window, { .focal_point = { 0.0F, 0.0F, 0.0F }, .initial_distance = 32.0F, .initial_azimuth = 0.5F, .initial_elevation = 0.3F }, {}, "assembly");
    window->show();
}
