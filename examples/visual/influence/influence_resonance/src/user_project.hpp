#include "MayaFlux/MayaFlux.hpp"
#include "MayaFlux/SimulationIncludes.hpp"
#include "MayaFlux/Nexus/Pheme/InfluenceList.hpp"

void settings()
{
}

namespace Fields {

using namespace MayaFlux::ShaderCompat;

const auto cavern = MF_FIELD_P(cavern, [](vec3 p, float t, vec4 a) -> float {
    vec3 sway = vec3(sin(p.y * 1.3f + t * 0.9f), sin(p.z * 1.1f + t * 0.75f), sin(p.x * 1.2f + t * 1.0f));
    vec3 q = (p + 0.3f * (0.5f + a.w) * sway) * 2.0f + vec3(0.0f, 0.0f, t * 0.35f);
    float g = sin(q.x) * cos(q.y) + sin(q.y) * cos(q.z) + sin(q.z) * cos(q.x);
    float near = 1.0f - smoothstep(0.0f, 2.2f, length(p - vec3(a.x, a.y, a.z)));
    float wall = abs(g) - (0.35f + 0.7f * a.w * near);
    float holes = sin(p.x * 1.3f + 1.0f + t * 0.25f) * sin(p.y * 1.1f + 2.0f - t * 0.18f)
        * sin(p.z * 1.7f + t * 0.12f);
    return max(wall, holes - 0.145f);
});

}

using Modal = Nodes::Network::ModalNetwork;
using Waveguide = Nodes::Network::WaveguideNetwork;
using Breath = Nodes::Generator::Random;

constexpr uint32_t columns = 3;
constexpr uint32_t layers = 2;
constexpr uint32_t depth = 2;
constexpr size_t modes = columns * layers * depth;
constexpr glm::vec3 room { 2.8F };
constexpr float reach = 1.6F;
constexpr float half_span = 1.8F;
constexpr float cell = 2.0F * half_span / 72.0F;
const glm::vec3 soft { 0.6F, 0.0F, 1.0F };

glm::vec3 hue(size_t mode)
{
    return Kinesis::hsv_to_rgb({ mode * (1.0F / modes), 0.7F, 1.0F });
}

glm::vec3 centre_of(size_t mode)
{
    const glm::vec3 cell(mode % columns, mode / columns % layers, mode / (columns * layers));
    return room * (2.0F * (cell + 0.5F) / glm::vec3(columns, layers, depth) - 1.0F);
}

size_t cell_of(const glm::vec3& at)
{
    const glm::vec3 unit = glm::clamp((at / room + 1.0F) * 0.5F, 0.0F, 0.999F);
    const glm::uvec3 found(unit * glm::vec3(columns, layers, depth));
    return found.x + columns * (found.y + layers * found.z);
}

glm::vec3 position_of(const ViewportBinding& eye)
{
    return glm::vec3(eye.first->read().first[3]);
}

/** One moment of the light: it bows the strings it falls on, hears what rings and takes its colour. */
void listen(const ViewportBinding& eye, Nexus::Agent& light, Modal& bells, Buffers::ComputeMeshBuffer& form,
    const std::vector<std::shared_ptr<Nexus::Emitter>>& lamps, const std::vector<std::shared_ptr<Breath>>& breaths,
    uint32_t frame)
{
    const glm::vec3 at = position_of(eye);
    glm::vec3 ringing(0.0F);
    float energy = 0.0F;

    for (const auto& mode : bells.get_modes()) {
        const float level = mode.amplitude;
        const float near = std::pow(std::max(0.0F, 1.0F - glm::distance(at, centre_of(mode.index)) / reach), 2.0F);
        breaths[mode.index]->set_range(-0.05 * near, 0.05 * near);
        lamps[mode.index]->set(Nexus::EmitterControls { .intensity = 12.0F * level });
        ringing += level * hue(mode.index);
        energy += level;
    }

    light.set(Nexus::PlacementControls { .position = at });
    light.set(Nexus::AgentControls {
        .intensity = 5.0F + 5.0F * energy,
        .radius = 3.2F,
        .color = energy > 0.01F ? ringing / energy : glm::vec3(1.0F),
        .attenuation = soft,
    });

    auto field = form.get_field_processor();
    const glm::vec3 centre = glm::floor(at / cell) * cell;
    field->set_bounds(centre - half_span, centre + half_span);
    field->set_params(glm::vec4(at, std::min(energy, 1.0F)));
    field->set_time(frame * (1.0F / 60.0F));
    if (frame % 2 == 0) {
        form.set_dirty();
    }
}

void compose()
{
    auto window = create_window({ "Influence", 960, 540 });

    IO::ImageDecodeOptions photograph;
    photograph.encoding = IO::ColorEncoding::Srgb;
    auto form = vega.mint(StructureConfig::Isosurface {
        .config = Buffers::ComputeMeshBuffer::Config {
            .source = Fields::cavern,
            .bounds_min = glm::vec3(-half_span),
            .bounds_max = glm::vec3(half_span),
            .resolution_x = 72,
            .resolution_y = 72,
            .resolution_z = 72,
        },
        .textures = { IO::ImageReader::load_texture("data/surface.jpg", photograph) },
        .render = { .target_window = window, .fragment_shader = "cavern.frag.spv" },
    });
    auto renderer = form->get_render_processor();

    auto& lights = make_persistent(Nexus::InfluenceList(24));
    lights.bind(renderer);
    auto& eye = make_persistent(bind_fly_preset(window, {
        .initial_eye = glm::vec3(0.8F, 0.8F, 0.0F),
        .initial_target = glm::vec3(0.8F, 0.8F, -1.0F),
        .near_plane = 0.05F,
        .move_speed = 0.7F,
    }));
    renderer->set_cull_mode(Portal::Graphics::CullMode::NONE);

    auto bells = vega.ModalNetwork(modes, 130.0, Modal::Spectrum::STRETCHED, 3.0) | Audio[{ 0, 1 }];
    bells->set_output_scale(0.15);

    auto& breaths = make_persistent(std::vector<std::shared_ptr<Breath>> {});
    for (const auto& mode : bells->get_modes()) {
        auto string = store(vega.WaveguideNetwork(Waveguide::WaveguideType::STRING, 2.0 * mode.base_frequency)
            | Audio[{ 0, 1 }]);
        auto breath = vega.Random(Kinesis::Stochastic::Algorithm::NORMAL);
        breath->set_range(0.0, 0.0);
        string->set({ .damping = 0.9993 });
        string->set_exciter_node(breath);
        string->set_exciter_type(Waveguide::ExciterType::CONTINUOUS);
        breaths.push_back(breath);
    }

    auto fabric = store(create_fabric("influence"));
    auto& lamps = make_persistent(std::vector<std::shared_ptr<Nexus::Emitter>> {});
    for (size_t mode = 0; mode < modes; ++mode) {
        auto lamp = make_persistent_shared<Nexus::Emitter>();
        lamp->set(Nexus::PlacementControls { .position = centre_of(mode) });
        lamp->set(Nexus::EmitterControls {
            .intensity = 0.0F, .radius = 2.4F, .color = hue(mode), .attenuation = soft });
        lamp->set_influence<Nexus::InfluenceBlock>(Nexus::InfluenceBlock::from, lights.target());
        lamps.push_back(lamp);
        fabric->wire(lamp).finalise();
    }

    schedule_pattern(
        [&](uint64_t) { return cell_of(position_of(eye)); },
        [bells](size_t mode) { bells->excite_mode(mode, 0.9); },
        std::vector<double> { 3.0, 5.0, 2.0, 4.0, 7.0 },
        "strikes", Vruta::ProcessingToken::FRAME_ACCURATE);

    auto& frame = make_persistent(0U);
    auto& agents = make_persistent(std::vector<std::shared_ptr<Nexus::Agent>> {});
    auto light = make_persistent_shared<Nexus::Agent>(
        0.1F,
        [&, form, bells](const Nexus::PerceptionContext&) {
            listen(eye, *agents[0], *bells, *form, lamps, breaths, ++frame);
        },
        [](const Nexus::InfluenceContext&) { });
    agents.push_back(light);
    light->set(Nexus::AgentControls { .color = glm::vec3(1.0F) });
    light->add_influence<Nexus::InfluenceBlock>(Nexus::InfluenceBlock::from)->add_target(lights.target());
    fabric->wire(light).finalise();
    fabric->commit_every(1.0 / 60.0, Vruta::ProcessingToken::FRAME_ACCURATE);

    window->show();
}
