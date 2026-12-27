#include "MayaFlux/MayaFlux.hpp"

void settings()
{
}

namespace Fields {

using namespace MayaFlux::ShaderCompat;

/**
 * The walls of a gyroid, swaying, with holes cut through them.
 * a.xyz is where the light is, and a.w how much is ringing, which thickens the walls near it.
 */
const auto cavern = MF_FIELD_P(cavern, [](vec3 p, float t, vec4 a) -> float {
    float scale = 1.25f;
    float sway = 0.08f;
    float thin = 0.35f;
    float swell = 0.2f;
    float spread = 2.2f;
    float sparse = 0.145f;
    float rounding = 0.6f;

    vec3 drift = vec3(sin(p.y * 1.3f + t * 0.9f), sin(p.z * 1.1f + t * 0.75f),
        sin(p.x * 1.2f + t));
    vec3 q = (p + sway * (0.5f + a.w) * drift) * scale;
    float g = sin(q.x) * cos(q.y) + sin(q.y) * cos(q.z) + sin(q.z) * cos(q.x);
    float near = 1.0f - smoothstep(0.0f, spread, length(p - vec3(a.x, a.y, a.z)));
    float wall = abs(g) - (thin + swell * a.w * near);
    float holes = sin(p.x * 1.3f + 1.0f + t * 0.25f) * sin(p.y * 1.1f + 2.0f - t * 0.18f)
        * sin(p.z * 1.7f + t * 0.12f);
    float cut = (holes - sparse) * 3.0f;
    float blend = max(rounding - abs(wall - cut), 0.0f) / rounding;
    return max(wall, cut) + blend * blend * rounding * 0.25f;
});

}

using Modal = Nodes::Network::ModalNetwork;
using Waveguide = Nodes::Network::WaveguideNetwork;
using Breath = Nodes::Generator::Random;

/** @brief The resonators, laid out through the room. */
constexpr struct {
    uint32_t columns = 3;
    uint32_t layers = 2;
    uint32_t depth = 2;
    size_t modes = columns * layers * depth;
} bank;

/** @brief The room and how far the ear carries. */
constexpr struct {
    glm::vec3 half { 2.8F };
    float hearing = 1.6F;
} space;

/** @brief The cells the walls are drawn on. */
constexpr struct {
    /** The block of space round the viewer in which the walls are built. */
    uint32_t cells = 72;
    float half_span = 2.8F;
    float cell = 2.0F * half_span / cells;
    float block_ahead = 0.4F;
    float light_ahead = 0.65F;
} grid;

/** @brief Where the camera starts and faces. */
constexpr struct {
    glm::vec3 start { -1.26F, 1.75F, 0.0F };
    glm::vec3 heading { -0.95F, 0.0F, -0.33F };
} flight;

const glm::vec3 soft { 0.6F, 0.0F, 1.0F };

/** Everything that sounds and shines, and what the light last heard of it. */
struct Hall {
    std::shared_ptr<Modal> bells;
    std::shared_ptr<Buffers::ComputeMeshBuffer> walls;
    std::shared_ptr<Nexus::Agent> light;
    std::vector<std::shared_ptr<Nexus::Emitter>> lamps;
    std::vector<std::shared_ptr<Breath>> breaths;
    std::array<float, bank.modes> heard {};
    size_t region {};
};

/** The colour of one bell. */
glm::vec3 hue(size_t mode)
{
    return Kinesis::hsv_to_rgb({ mode * (1.0F / bank.modes), 0.7F, 1.0F });
}

/** The middle of the region a bell belongs to. */
glm::vec3 centre_of(size_t mode)
{
    const glm::vec3 slot(mode % bank.columns, mode / bank.columns % bank.layers, mode / (bank.columns * bank.layers));
    return space.half * (2.0F * (slot + 0.5F) / glm::vec3(bank.columns, bank.layers, bank.depth) - 1.0F);
}

/** The region a place is in, which is the bell it strikes. */
size_t region_of(const glm::vec3& at)
{
    const glm::vec3 unit = glm::clamp((at / space.half + 1.0F) * 0.5F, 0.0F, 0.999F);
    const glm::uvec3 found(unit * glm::vec3(bank.columns, bank.layers, bank.depth));
    return found.x + bank.columns * (found.y + bank.layers * found.z);
}

/**
 * One moment of the light: it bows the strings it falls on, hears what rings and takes its colour.
 */
void listen(const ViewportBinding& eye, Hall& hall, float time)
{
    const glm::mat4 placement = eye.first->read().first;
    const glm::vec3 from(placement[3]);
    const glm::vec3 forward(-placement[2]);
    const glm::vec3 at = from + grid.light_ahead * forward;
    hall.region = region_of(at);

    glm::vec3 ringing(0.0F);
    float energy = 0.0F;
    for (const auto& mode : hall.bells->get_modes()) {
        const float sounding = mode.amplitude;
        float& level = hall.heard[mode.index];
        level = glm::mix(level, sounding, 0.08F);

        const float away = glm::distance(at, centre_of(mode.index)) / space.hearing;
        const float near = std::max(0.0F, 1.0F - away);
        hall.breaths[mode.index]->set_range(-0.05 * near * near, 0.05 * near * near);
        hall.lamps[mode.index]->set(Nexus::EmitterControls { .intensity = 12.0F * level });
        ringing += level * hue(mode.index);
        energy += level;
    }

    const glm::vec3 heard = ringing / std::max(energy, 1e-4F);
    hall.light->set(Nexus::PlacementControls { .position = at });
    hall.light->set(Nexus::AgentControls {
        .intensity = 5.0F + 5.0F * energy,
        .radius = 3.2F,
        .color = glm::mix(glm::vec3(1.0F), heard, glm::smoothstep(0.0F, 0.05F, energy)),
        .attenuation = soft,
    });

    const glm::vec3 block = glm::floor((from + grid.block_ahead * forward) / grid.cell) * grid.cell;
    hall.walls->set_bounds(block - grid.half_span, block + grid.half_span);
    auto field = hall.walls->get_field_processor();
    field->set_params(glm::vec4(at, std::min(energy, 1.0F)));
    field->set_time(time);
    hall.walls->set_dirty();
}

void compose()
{
    auto window = create_window({ "Influence", 1920, 1080 });
    auto& hall = make_persistent<Hall>();

    IO::ImageDecodeOptions photograph;
    photograph.encoding = IO::ColorEncoding::Srgb;
    hall.walls = vega.mint(StructureConfig::Isosurface {
        .config = Buffers::ComputeMeshBuffer::Config {
            .source = Fields::cavern,
            .bounds_min = glm::vec3(-grid.half_span),
            .bounds_max = glm::vec3(grid.half_span),
            .resolution_x = grid.cells,
            .resolution_y = grid.cells,
            .resolution_z = grid.cells,
        },
        .textures = { IO::ImageReader::load_texture("data/surface.jpg", photograph) },
        .render = { .target_window = window, .fragment_shader = "cavern.frag.spv" },
    });
    auto renderer = hall.walls->get_render_processor();

    auto& lights = make_persistent(Nexus::InfluenceList(24));
    lights.bind(renderer);
    auto& eye = make_persistent(bind_fly_preset(window, {
        .initial_eye = flight.start,
        .initial_target = flight.start + flight.heading,
        .fov_radians = glm::radians(75.0F),
        .near_plane = 0.05F,
        .move_speed = 0.7F,
    }));
    renderer->set_cull_mode(Portal::Graphics::CullMode::NONE);

    hall.bells = vega.ModalNetwork(bank.modes, 130.0, Modal::Spectrum::STRETCHED, 3.0) | Audio[{ 0, 1 }];
    hall.bells->set_output_scale(0.15);

    for (const auto& mode : hall.bells->get_modes()) {
        auto string = store(
            vega.WaveguideNetwork(Waveguide::WaveguideType::STRING, 2.0 * mode.base_frequency)
            | Audio[{ 0, 1 }]);
        auto breath = vega.Random(Kinesis::Stochastic::Algorithm::NORMAL);
        breath->set_range(0.0, 0.0);
        string->set({ .damping = 0.9993 });
        string->set_exciter_node(breath);
        string->set_exciter_type(Waveguide::ExciterType::CONTINUOUS);
        hall.breaths.push_back(breath);
    }

    auto fabric = store(create_fabric("influence"));
    for (size_t mode = 0; mode < bank.modes; ++mode) {
        auto lamp = make_persistent_shared<Nexus::Emitter>();
        lamp->set(Nexus::PlacementControls { .position = centre_of(mode) });
        lamp->set(Nexus::EmitterControls {
            .intensity = 0.0F, .radius = 2.4F, .color = hue(mode), .attenuation = soft });
        lamp->set_influence<Nexus::InfluenceBlock>(Nexus::InfluenceBlock::from, lights.target());
        hall.lamps.push_back(lamp);
        fabric->wire(lamp).finalise();
    }

    schedule_pattern(
        [&](uint64_t) { return hall.region; },
        [&](size_t mode) { hall.bells->excite_mode(mode, 0.9); },
        std::vector<double> { 3.0, 5.0, 2.0, 4.0, 7.0 },
        "strikes");

    auto& clock = make_persistent(0.0F);
    hall.light = make_persistent_shared<Nexus::Agent>(
        0.1F,
        [&](const Nexus::PerceptionContext&) {
            clock += 1.0F / 60.0F;
            listen(eye, hall, clock);
        },
        [](const Nexus::InfluenceContext&) { });
    hall.light->set(Nexus::AgentControls { .color = glm::vec3(1.0F) });
    hall.light->add_influence<Nexus::InfluenceBlock>(Nexus::InfluenceBlock::from)
        ->add_target(lights.target());
    fabric->wire(hall.light).finalise();
    fabric->commit_every(1.0 / 60.0, Vruta::ProcessingToken::FRAME_ACCURATE);

    window->show();
}
