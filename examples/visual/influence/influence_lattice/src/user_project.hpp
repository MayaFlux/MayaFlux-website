#include "MayaFlux/MayaFlux.hpp"

void settings()
{
}

/** @brief How a walker behaves. */
constexpr struct {
    float hover = 0.35F;
    float sight = 0.8F;
    float personal = 0.3F;
    float lift_time = 24.0F;
    float frame = 0.02F;
    glm::vec2 field { 0.85F, 0.5F };
} flock;

/** One function's moment: it drifts, gives way to near ones, borrows colour and feels the crowd. */
void sense(Nexus::Agent& self, const std::vector<std::shared_ptr<Nexus::Agent>>& agents,
    const Nexus::PerceptionContext& ctx, glm::vec2& velocity, const glm::vec3& home, float clock)
{
    const glm::vec2 here(ctx.position.x, ctx.position.z);
    glm::vec2 push = 0.004F * glm::vec2(std::sin(clock + 2.1F * self.id()), std::cos(0.7F * clock));
    glm::vec3 colour = *self.color();
    float crowd = 0.0F;

    for (const auto& hit : ctx.spatial_results) {
        for (const auto& other : agents) {
            if (other->id() != hit.id || hit.id == self.id()) {
                continue;
            }
            const glm::vec3 there = *other->position();
            const float distance = std::sqrt(hit.distance_sq);
            const float close = 1.0F - distance / flock.sight;
            const float gap = distance < flock.personal ? 0.006F * (flock.personal - distance) : -0.0006F;
            push += gap * glm::normalize(here - glm::vec2(there.x, there.z));
            colour = glm::mix(colour, *other->color(), 0.03F * close);
            crowd += close;
        }
    }

    velocity = 0.97F * velocity + push;
    glm::vec2 at = here + velocity;
    for (int axis = 0; axis < 2; ++axis) {
        if (std::abs(at[axis]) > flock.field[axis]) {
            velocity[axis] = -velocity[axis];
            at[axis] = std::clamp(at[axis], -flock.field[axis], flock.field[axis]);
        }
    }

    self.set(Nexus::PlacementControls { .position = glm::vec3(at.x, flock.hover, at.y) });
    self.set(Nexus::AgentControls {
        .intensity = 0.5F + 0.4F * crowd,
        .radius = 0.8F + 0.3F * crowd,
        .color = glm::mix(colour, home, 0.015F),
        .size = std::min(clock / flock.lift_time, 1.0F),
    });
}

void compose()
{
    auto window = create_window({ "Influence", 960, 540 });

    IO::ImageDecodeOptions photograph;
    photograph.encoding = IO::ColorEncoding::Srgb;
    auto lattice = vega.mint(StructureConfig::Object {
        .mesh = Kinesis::generate_grid(glm::vec3(0.0F), 1.125F, 2.0F, 135, 240),
        .textures = { IO::ImageReader::load_texture("data/picture.jpg", photograph) },
        .render = {
            .target_window = window,
            .vertex_shader = "lattice.vert.spv",
            .fragment_shader = "lattice.frag.spv",
        },
    });
    auto renderer = lattice->get_render_processor();

    auto& lights = make_persistent(Nexus::InfluenceList(8));
    lights.bind(renderer);

    bind_fly_preset(window, {
        .initial_eye = glm::vec3(0.0F, 0.7F, 0.9F),
        .initial_target = glm::vec3(0.0F, 0.0F, 0.2F),
        .move_speed = 0.6F,
    });
    renderer->set_cull_mode(Portal::Graphics::CullMode::NONE);

    auto& colours = make_persistent(std::vector<glm::vec3> {
        { 1.0F, 0.5F, 0.25F }, { 0.3F, 0.8F, 1.0F }, { 1.0F, 0.3F, 0.6F },
        { 0.5F, 1.0F, 0.4F }, { 1.0F, 0.85F, 0.3F } });
    auto& agents = make_persistent(std::vector<std::shared_ptr<Nexus::Agent>> {});
    auto& velocities = make_persistent(std::vector<glm::vec2>(colours.size()));
    auto& clock = make_persistent(0.0F);
    auto fabric = store(create_fabric("influence"));

    for (size_t i = 0; i < colours.size(); ++i) {
        auto agent = make_persistent_shared<Nexus::Agent>(
            flock.sight,
            [&, i](const Nexus::PerceptionContext& ctx) {
                clock += i == 0 ? flock.frame : 0.0F;
                sense(*agents[i], agents, ctx, velocities[i], colours[i], clock);
            },
            [](const Nexus::InfluenceContext&) { });

        const float angle = glm::two_pi<float>() * i / colours.size();
        agent->set(Nexus::PlacementControls {
            .position = glm::vec3(0.6F * std::cos(angle), flock.hover, 0.35F * std::sin(angle)) });
        agent->set(Nexus::AgentControls { .color = colours[i] });
        agent->add_influence<Nexus::InfluenceBlock>(Nexus::InfluenceBlock::from)
            ->add_target(lights.target());
        agents.push_back(agent);
        fabric->wire(agent).finalise();
    }
    fabric->commit_every(1.0 / 60.0, Vruta::ProcessingToken::FRAME_ACCURATE);

    window->show();
}
