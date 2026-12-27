#pragma once

#include "MayaFlux/MayaFlux.hpp"
#include "MayaFlux/SimulationIncludes.hpp"
#include "MayaFlux/IO/Detail/IOTransitions.hpp"
#include "MayaFlux/Kinesis/Radiometry/Prefilter.hpp"

/** A cabinet of cut stones. Every one is made of something else, and the light and what surrounds them keep changing. */

void settings()
{
}

// The scene

/** @brief The repeating time of the scene. */
constexpr struct {
    float period = 12.0F; ///< the scene repeats every twelve seconds: everything that moves turns a whole number of times in it
    float beat = glm::two_pi<float>() / period;
    float frame = 1.0F / 60.0F;
} turn;

/** @brief Where the eye stands and the wall behind. */
constexpr struct {
    float camera_distance = 17.0F; ///< also how the placement judges what overlaps on screen
    float wall_depth = -11.0F;
    glm::vec2 wall_size { 64.0F, 36.0F };
} stage;

/** @brief How the stones are placed. */
constexpr struct {
    int stones = 30;
    int tries = 4000;
    glm::vec2 reach { 12.0F, 6.0F }; ///< how far out the stones are placed, across and up
    float front = 4.5F; ///< the middle of the cabinet comes forward to here
    float depth = 11.0F; ///< and the edges go this far back
    float edge_bias = 0.55F; ///< below 1, more stones sit toward the edges
    float spacing = 0.8F * 1.1F; ///< how close two stones may sit on screen, as a share of their sizes
} cabinet;

/** @brief How big a stone is, by where it sits. */
constexpr struct {
    float scale = 1.15F;
    glm::vec2 size { 0.9F, 1.4F };
    float at_centre = 1.3F; ///< stones in the middle are this much bigger
    float edge_shrink = 0.5F; ///< and shrink by this toward the edges
} sizing;

// The lamp

/** @brief The swinging lamp. */
constexpr struct {
    glm::vec3 path { 11.0F, 4.0F, 6.0F }; ///< how far it swings across, up and toward you
    float front = 4.0F;
    float strength = 1600.0F;
    float reach = 70.0F;
} swing;

const glm::vec3 lamp_colour { 1.0F, 0.95F, 0.85F };

// What the program rewrites every frame

/** @brief What the glasses do to light, and how that changes. */
constexpr struct {
    float least_refraction = 1.2F; ///< how strongly the glasses bend light, from this
    float refraction_swing = 0.6F; ///< up by this much
    float thinnest_film = 150.0F; ///< the colour film's thickness in nanometres, from this
    float film_swing = 250.0F; ///< up by this much
    float film_spread = 400.0F; ///< and its thickest part this much thicker again
} glazing;

/** @brief Where two numbers sit in a material. */
constexpr struct {
    /**
     * Where make_layer_table keeps two numbers of a material, for writing them while the scene runs:
     * value 16 holds the index of refraction in x, value 21 the film's least and most thickness in y and z.
     */
    size_t refraction = 16;
    size_t film = 21;
} material_value;

// The shapes

/** Flat triangles with a normal and a tangent each, turned to face away from the middle. */
Kakshya::MeshData faceted(const std::vector<std::array<glm::vec3, 3>>& triangles)
{
    constexpr glm::vec3 tangent_nudge { 1e-4F }; ///< keeps the tangent defined on a face that looks straight up or down
    std::vector<Kakshya::MeshVertex> vertices;
    std::vector<uint32_t> indices;
    for (auto [a, b, c] : triangles) {
        glm::vec3 n = glm::normalize(glm::cross(b - a, c - a));
        if (glm::dot(n, a + b + c) < 0.0F) {
            std::swap(b, c);
            n = -n;
        }
        const glm::vec4 tangent(glm::normalize(glm::cross(glm::vec3(0.0F, 1.0F, 0.0F), n) + tangent_nudge), 1.0F);
        for (const auto& p : { a, b, c }) {
            Kakshya::MeshVertex v;
            v.position = p;
            v.normal = n;
            v.tangent = tangent;
            v.uv = { 0.5F + 0.5F * p.x, 0.5F + 0.5F * p.z };
            indices.push_back(vertices.size());
            vertices.push_back(v);
        }
    }
    return Kakshya::MeshData::from_vertices(vertices, std::span<const uint32_t>(indices)).value();
}

/** Corner i of a ring of the given sides, radius and height, turned a little so no facet faces straight ahead. */
glm::vec3 round_at(int i, int sides, float radius, float y)
{
    constexpr float turned = 0.2F;
    const float a = glm::two_pi<float>() * (i % sides) / sides + turned;
    return { radius * std::cos(a), y, radius * std::sin(a) };
}

/** A cut stone: a flat table, eight facets of crown and eight of pavilion running down to a point. */
Kakshya::MeshData gem()
{
    constexpr int facets = 8;
    constexpr float table_height = 0.45F;
    constexpr float table_radius = 0.55F;
    constexpr float girdle_radius = 1.0F;
    const glm::vec3 table_centre { 0.0F, table_height, 0.0F };
    const glm::vec3 point { 0.0F, -1.0F, 0.0F };
    std::vector<std::array<glm::vec3, 3>> t;
    for (int i = 0; i < facets; ++i) {
        const glm::vec3 table = round_at(i, facets, table_radius, table_height);
        const glm::vec3 next_table = round_at(i + 1, facets, table_radius, table_height);
        const glm::vec3 girdle = round_at(i, facets, girdle_radius, 0.0F);
        const glm::vec3 next_girdle = round_at(i + 1, facets, girdle_radius, 0.0F);
        t.push_back({ table_centre, table, next_table });
        t.push_back({ table, girdle, next_girdle });
        t.push_back({ table, next_girdle, next_table });
        t.push_back({ girdle, point, next_girdle });
    }
    return faceted(t);
}

/** A six sided column of crystal, pointed at both ends. */
Kakshya::MeshData column()
{
    constexpr int sides = 6;
    constexpr float radius = 0.5F;
    constexpr float shoulder = 0.6F;
    constexpr float foot = -0.9F;
    const glm::vec3 top { 0.0F, 1.3F, 0.0F };
    const glm::vec3 bottom { 0.0F, -1.5F, 0.0F };
    std::vector<std::array<glm::vec3, 3>> t;
    for (int i = 0; i < sides; ++i) {
        const glm::vec3 upper = round_at(i, sides, radius, shoulder);
        const glm::vec3 next_upper = round_at(i + 1, sides, radius, shoulder);
        const glm::vec3 lower = round_at(i, sides, radius, foot);
        const glm::vec3 next_lower = round_at(i + 1, sides, radius, foot);
        t.push_back({ upper, lower, next_lower });
        t.push_back({ upper, next_lower, next_upper });
        t.push_back({ upper, next_upper, top });
        t.push_back({ lower, bottom, next_lower });
    }
    return faceted(t);
}

/** A smooth ball. */
Kakshya::MeshData marble()
{
    constexpr float radius = 0.9F;
    return Kinesis::generate_parametric_surface([](float u, float v) {
        const float theta = u * glm::two_pi<float>();
        const float phi = v * glm::pi<float>();
        return radius * glm::vec3(std::sin(phi) * std::cos(theta), std::cos(phi), std::sin(phi) * std::sin(theta));
    },
        32, 24);
}

/** A thick ring. */
Kakshya::MeshData ring()
{
    constexpr float radius = 0.75F;
    constexpr float thickness = 0.3F;
    return Kinesis::generate_parametric_surface([](float u, float v) {
        const float a = u * glm::two_pi<float>();
        const float b = v * glm::two_pi<float>();
        const float r = radius + thickness * std::cos(b);
        return glm::vec3(r * std::cos(a), thickness * std::sin(b), r * std::sin(a));
    },
        40, 20);
}

/** A flat lens, thick in the middle and thin at the rim. */
Kakshya::MeshData lens()
{
    constexpr float radius = 1.1F;
    constexpr float thickness = 0.4F;
    return Kinesis::generate_parametric_surface([](float u, float v) {
        const float theta = u * glm::two_pi<float>();
        const float phi = v * glm::pi<float>();
        return glm::vec3(radius * std::sin(phi) * std::cos(theta), thickness * std::cos(phi), radius * std::sin(phi) * std::sin(theta));
    },
        32, 24);
}

/** A trefoil knot drawn as a thick tube. */
Kakshya::MeshData knot()
{
    constexpr float size = 0.22F;
    constexpr float tube = 0.16F;
    const auto path = Kinesis::sample_parametric_curve([](float t) {
        const float a = t * glm::two_pi<float>();
        return size * glm::vec3(std::sin(a) + 2.0F * std::sin(2.0F * a), std::cos(a) - 2.0F * std::cos(2.0F * a), -std::sin(3.0F * a));
    },
        120);
    return Kinesis::generate_tube(path, [](float) { return tube; }, 10, true);
}

// What the stones are made of

/** The twelve materials, by name. A stone names one by number, and these are the numbers. */
enum Material : uint32_t {
    ClearGlass,
    TealGlass,
    AmberGlass,
    RoseGlass,
    FrostedGlass,
    Gold,
    Mirror,
    BrushedMetal,
    ColourFilm,
    RedCoat,
    Velvet,
    Glow,
    MaterialCount
};
constexpr uint32_t glass_count = FrostedGlass + 1; ///< the glasses come first

/** One material: its colour, and what it does to light. No pictures. */
Kakshya::MeshAssemblyMaterial material(const glm::vec4& colour, const std::function<void(Kakshya::MeshAssemblySurface&)>& shape)
{
    Kakshya::MeshAssemblySurface surface;
    surface.base_color = colour;
    shape(surface);
    Kakshya::MeshAssemblyMaterial out { .name = "stone" };
    out.facets.set(surface);
    return out;
}

/** The materials, in the order of the names above. */
std::vector<Kakshya::MeshAssemblyMaterial> materials()
{
    const glm::vec4 white(1.0F);
    std::vector<Kakshya::MeshAssemblyMaterial> out(MaterialCount);
    out[ClearGlass] = material(white, [](auto& s) { s.roughness = 0.0F; s.transmission = 1.0F; s.thickness = 0.8F; });
    out[TealGlass] = material(white, [](auto& s) { s.roughness = 0.02F; s.transmission = 1.0F; s.thickness = 0.8F; s.attenuation_distance = 0.7F; s.attenuation_color = { 0.1F, 0.75F, 0.65F }; });
    out[AmberGlass] = material(white, [](auto& s) { s.roughness = 0.02F; s.transmission = 1.0F; s.thickness = 0.8F; s.attenuation_distance = 0.6F; s.attenuation_color = { 1.0F, 0.5F, 0.08F }; });
    out[RoseGlass] = material(white, [](auto& s) { s.roughness = 0.02F; s.transmission = 1.0F; s.thickness = 0.8F; s.attenuation_distance = 0.5F; s.attenuation_color = { 0.95F, 0.15F, 0.5F }; });
    out[FrostedGlass] = material(white, [](auto& s) { s.roughness = 0.45F; s.transmission = 1.0F; s.thickness = 0.5F; });
    out[Gold] = material({ 1.0F, 0.78F, 0.35F, 1.0F }, [](auto& s) { s.metallic = 1.0F; s.roughness = 0.18F; });
    out[Mirror] = material({ 0.95F, 0.95F, 0.97F, 1.0F }, [](auto& s) { s.metallic = 1.0F; s.roughness = 0.02F; });
    out[BrushedMetal] = material({ 0.9F, 0.9F, 0.92F, 1.0F }, [](auto& s) { s.metallic = 1.0F; s.roughness = 0.4F; s.anisotropy = 0.95F; });
    out[ColourFilm] = material({ 0.02F, 0.02F, 0.02F, 1.0F }, [](auto& s) { s.roughness = 0.25F; s.iridescence = 1.0F; s.iridescence_thickness_min = 200.0F; s.iridescence_thickness_max = 800.0F; });
    out[RedCoat] = material({ 0.7F, 0.04F, 0.04F, 1.0F }, [](auto& s) { s.roughness = 0.6F; s.clearcoat = 1.0F; s.clearcoat_roughness = 0.04F; });
    out[Velvet] = material({ 0.05F, 0.02F, 0.08F, 1.0F }, [](auto& s) { s.roughness = 0.9F; s.sheen_color = { 0.35F, 0.45F, 1.0F }; s.sheen_roughness = 0.4F; });
    out[Glow] = material({ 0.02F, 0.03F, 0.04F, 1.0F }, [](auto& s) { s.roughness = 0.6F; s.emissive = { 0.2F, 0.9F, 1.0F }; });
    for (uint32_t i = 0; i < MaterialCount; ++i) {
        out[i].name = "stone" + std::to_string(i);
    }
    return out;
}

// The room the shiny stones reflect

const glm::vec3 room_low { 0.02F, 0.025F, 0.04F };
const glm::vec3 room_high { 0.06F, 0.07F, 0.1F };
const glm::vec3 overhead_strip { 6.0F, 5.6F, 5.0F }; ///< brighter than white, so it shows in reflections
const glm::vec3 cyan_panel { 0.3F, 2.4F, 3.0F };
const glm::vec3 amber_panel { 3.2F, 1.5F, 0.3F };

/** A dark room with soft boxes: one strip overhead and a cyan and an amber panel at the sides, which are what shiny stones show of their surroundings. */
Kinesis::SurroundRadiance room()
{
    constexpr uint32_t width = 64;
    constexpr uint32_t height = 32;
    constexpr uint32_t blur_size = 128;
    std::vector<float> pixels;
    for (uint32_t y = 0; y < height; ++y) {
        for (uint32_t x = 0; x < width; ++x) {
            const glm::vec2 cell((x + 0.5F) / width, (y + 0.5F) / height);
            const glm::vec3 d = Kinesis::grid_direction(cell);
            glm::vec3 c = glm::mix(room_low, room_high, 0.5F + 0.5F * d.y);
            if (d.y > 0.7F && std::abs(d.x) < 0.5F) {
                c = overhead_strip;
            }
            if (d.x < -0.6F && std::abs(d.y) < 0.4F) {
                c = cyan_panel;
            }
            if (d.x > 0.6F && std::abs(d.y - 0.1F) < 0.3F) {
                c = amber_panel;
            }
            pixels.insert(pixels.end(), { c.x, c.y, c.z });
        }
    }
    return Kinesis::prefilter_surround({ .pixels = pixels, .width = width, .height = height, .channels = 3 }, blur_size);
}

// Placing the stones

/** The next value in a fixed sequence, so every run is the same. Call it once per statement, so every compiler hands out the values in the same order. */
float unit(float lo = 0.0F, float hi = 1.0F)
{
    static uint32_t n = 0;
    return lo + (hi - lo) * Kinesis::Stochastic::hashed_unit(n++);
}

/** A whole number from lo to hi, by chance. */
int whole(int lo, int hi)
{
    const int step = unit(0.0F, hi - lo + 0.99F);
    return lo + step;
}

/** One of count things, by chance. */
uint32_t pick(uint32_t count)
{
    const uint32_t chosen = unit(0.0F, count);
    return chosen % count;
}

/** Where a stone lives and how it moves: a home somewhere in a deep room, a drift of its own in all three directions, a size and a spin. */
struct Stone {
    glm::vec3 home { 0.0F };
    glm::vec3 drift { 0.0F };
    glm::vec3 phase { 0.0F };
    glm::ivec3 beats { 1 }; ///< whole turns of the drift in one period, along each axis
    glm::vec3 axis { 0.0F, 1.0F, 0.0F };
    float size { 1.0F };
    int turns { 1 }; ///< whole spins in one period, either way
    uint32_t material { 0 };
};

/** How much bigger a stone at this depth looks than one at the wall's plane. */
float seen_from_camera(float depth)
{
    return stage.camera_distance / (stage.camera_distance - depth);
}

/** Up to stone_count stones, each far enough from the others on screen, each made of one of the table's entries. */
std::vector<Stone> place_stones(uint32_t entries)
{
    std::vector<Stone> placed;
    for (int tries = 0; placed.size() < cabinet.stones && tries < cabinet.tries; ++tries) {
        const float angle = unit(0.0F, glm::two_pi<float>());
        const float edge = std::pow(unit(), cabinet.edge_bias);
        const float size = sizing.scale * unit(sizing.size.x, sizing.size.y) * (sizing.at_centre - sizing.edge_shrink * edge);
        const float jiggle = unit(-1.0F, 1.0F);
        const glm::vec3 home { cabinet.reach.x * edge * std::cos(angle), cabinet.reach.y * edge * std::sin(angle), cabinet.front - cabinet.depth * edge * edge + jiggle };
        const float seen = seen_from_camera(home.z);
        bool crowded = false;
        for (const auto& other : placed) {
            const float other_seen = seen_from_camera(other.home.z);
            const float apart = glm::distance(glm::vec2(home) * seen, glm::vec2(other.home) * other_seen);
            crowded = crowded || apart < cabinet.spacing * (size * seen + other.size * other_seen);
        }
        if (crowded) {
            continue;
        }
        Stone stone { .home = home, .size = size };
        stone.drift = { unit(0.2F, 0.5F), unit(0.2F, 0.5F), unit(0.8F, 1.6F) };
        stone.phase = { unit(0.0F, glm::two_pi<float>()), unit(0.0F, glm::two_pi<float>()), unit(0.0F, glm::two_pi<float>()) };
        stone.beats = { whole(1, 3), whole(1, 3), whole(1, 3) };
        const float axis_x = unit(-1.0F, 1.0F);
        const float axis_y = unit(0.2F, 1.0F);
        const float axis_z = unit(-1.0F, 1.0F);
        stone.axis = glm::normalize(glm::vec3(axis_x, axis_y, axis_z));
        const int direction = unit() < 0.5F ? -1 : 1;
        stone.turns = direction * whole(1, 2);
        stone.material = pick(entries);
        placed.push_back(stone);
    }
    return placed;
}

/** Where a stone is at a moment: home plus its drift, spinning about its axis. */
glm::mat4 stone_at(const Stone& stone, float t)
{
    const glm::vec3 wave = glm::sin(turn.beat * glm::vec3(stone.beats) * t + stone.phase);
    const glm::vec3 at = stone.home + stone.drift * wave;
    const float spin = turn.beat * stone.turns * t + stone.phase.x;
    return glm::translate(glm::mat4(1.0F), at) * glm::rotate(glm::mat4(1.0F), spin, stone.axis) * glm::scale(glm::mat4(1.0F), glm::vec3(stone.size));
}

void compose()
{
    auto window = create_window({ "Cabinet", 1920, 1080 });
    window->show();

    const auto table = IO::Detail::make_layer_table(materials(), "stones");
    if (!table) {
        return;
    }

    const std::array<Kakshya::MeshData, 6> shapes { gem(), column(), marble(), ring(), lens(), knot() };
    const auto placed = place_stones(table->entry_count());
    std::array<std::vector<Stone>, 6> stones; // the stones of each shape
    for (size_t i = 0; i < placed.size(); ++i) {
        stones[i % shapes.size()].push_back(placed[i]);
    }

    auto clock = std::make_shared<float>(0.0F);
    auto lights = std::make_shared<Nexus::InfluenceList>();
    lights->set_surround(room());
    std::vector<std::function<void(const Nexus::InfluenceBlock&)>> lamps;
    std::vector<std::shared_ptr<Buffers::RenderProcessor>> renderers;

    for (size_t k = 0; k < shapes.size(); ++k) {
        auto form = vega.MeshWriterNode();
        form->set_mesh(shapes[k]);
        auto group = vega.InstanceNetwork() | Graphics;
        auto field = group->create_operator<Nodes::Network::InstanceFieldOperator>();
        for (const auto& stone : stones[k]) {
            const auto index = group->add_slot("stone", form);
            group->get_slot(index).texture = stone.material;
            field->bind_transform(index, [stone, clock](const glm::mat4&) { return stone_at(stone, *clock); });
        }
        auto buffer = vega.InstanceNetworkBuffer(group) | Graphics;
        buffer->set_layer_table(table); // before setup_rendering, so the stones draw from it
        buffer->setup_rendering({ .target_window = window, .fragment_shader = "instance_lit.frag.spv" });
        auto renderer = buffer->get_render_processor();
        lights->bind(renderer);
        lamps.push_back(Nexus::bind_influence_block(renderer));
        renderers.push_back(renderer);
    }

    IO::ImageDecodeOptions photograph; // four channels by default
    photograph.encoding = IO::ColorEncoding::Srgb; // how a photograph or a scan is stored
    auto wall = vega.mint(StructureConfig::Object {
        .mesh = Kinesis::generate_parametric_surface([](float u, float v) { return glm::vec3(stage.wall_size.x * (u - 0.5F), stage.wall_size.y * (v - 0.5F), stage.wall_depth); }, 2, 2),
        .textures = { IO::ImageReader::load_texture("data/backdrop.jpg", photograph) },
        .render = { .target_window = window },
    });
    renderers.push_back(wall->get_render_processor());

    schedule_metro(turn.frame, [clock, lamps, table] {
        *clock += turn.frame;
        const float t = *clock;

        Nexus::InfluenceBlock lamp;
        lamp.position = { swing.path.x * std::cos(turn.beat * t), swing.path.y * std::sin(2.0F * turn.beat * t), swing.front + swing.path.z * std::sin(turn.beat * t) };
        lamp.color = lamp_colour;
        lamp.intensity = swing.strength;
        lamp.radius = swing.reach;
        for (const auto& send : lamps) {
            send(lamp);
        }

        for (uint32_t glass = 0; glass < glass_count; ++glass) {
            auto values = table->get_values(glass);
            values[material_value.refraction].x = glazing.least_refraction + glazing.refraction_swing * (0.5F + 0.5F * std::sin(turn.beat * t + glass));
            table->set_values(glass, values);
        }
        auto film = table->get_values(ColourFilm);
        film[material_value.film].y = glazing.thinnest_film + glazing.film_swing * (0.5F + 0.5F * std::sin(2.0F * turn.beat * t));
        film[material_value.film].z = film[material_value.film].y + glazing.film_spread;
        table->set_values(ColourFilm, film); }, "clock", Vruta::ProcessingToken::FRAME_ACCURATE);

    const auto view = Kinesis::look_at_perspective({ 0.0F, 0.5F, stage.camera_distance }, { 0.0F, 0.0F, -2.0F }, glm::radians(45.0F), 16.0F / 9.0F, 0.1F, 150.0F);
    for (const auto& renderer : renderers) {
        renderer->set_view_transform(view);
    }
}
