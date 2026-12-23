#pragma once

#include "MayaFlux/MayaFlux.hpp"

#include "MayaFlux/Buffers/State/RaymarchBuffer.hpp"

void settings()
{
}

namespace {

constexpr size_t joints = 5;
constexpr size_t stirrers = 64;
using Pose = std::array<glm::quat, joints>;

Pose still()
{
    Pose pose;
    pose.fill(glm::quat(1.0F, 0.0F, 0.0F, 0.0F));
    return pose;
}

/** A movement made by a hand: how far it went across and down, turned into the arm's joints. */
Pose gesture_at(glm::vec2 moved)
{
    constexpr std::array<float, joints> across { 2.4F, 0.0F, 0.4F, 0.0F, 0.8F };
    constexpr std::array<float, joints> down { 0.0F, 1.6F, 1.4F, 1.1F, 0.6F };
    Pose pose;
    for (size_t k = 0; k < joints; ++k) {
        pose[k] = glm::angleAxis(moved.x * across[k], glm::vec3(0.0F, 1.0F, 0.0F))
            * glm::angleAxis(moved.y * down[k], glm::vec3(1.0F, 0.0F, 0.0F));
    }
    return pose;
}

struct Hand {
    std::vector<Pose> take;
    std::optional<glm::vec2> pressed;
    size_t at {};
    Pose now = still();
};

/** How the rover's own time is running. */
struct Transport {
    double pace { 1.5 };
    bool held {};
};

/** One part of the rover, and where it was last seen. */
struct Part {
    MayaFlux::Nexus::Wiring::PlacementFn placement;
    std::optional<glm::vec3> last;
};

/** Something moving through the air, as drag.comp and smoke.comp read it. */
struct Stirrer {
    glm::vec4 at_radius;
    glm::vec4 velocity_rate;
};

}

/**
 * @brief The rover's movement stirs the air around it, and the air keeps what it was given.
 *
 * Choose data/models/perseverance.glb. Every part of the rover that moves drags the air along and
 * leaves smoke, more the faster it goes. Left drag adds a movement of your own to the arm, which
 * loops. Up and down change the pace, R runs the rover's time backwards and Space holds it. Right
 * drag looks around, W A S D Q E move and the wheel closes in.
 */
void compose()
{
    auto window = create_window({ "What a movement leaves", 1280, 720 });
    auto tapestry = store(create_tapestry());
    auto fabric = tapestry->create_fabric("wake");
    auto orchestrator = create_orchestrator(tapestry);
    const auto [assembly, rover, rows] = orchestrate_chosen_model(orchestrator);
    if (!rover) {
        return;
    }

    Kakshya::MeshAssemblyMotion deployment { .name = "deployment", .channels = {} };
    for (const auto& part : assembly->get_data().motions) {
        const auto& channels = part.channels;
        deployment.channels.insert(deployment.channels.end(), channels.begin(), channels.end());
    }
    const auto whole = assembly->add_motion(std::move(deployment));
    if (!whole) {
        MF_PRINT("[wake] two motions move the same part\n");
        return;
    }
    const auto motion = Kakshya::MeshAssemblyMotionFrames::create(assembly, *whole);

    std::array<uint64_t, joints> arm {};
    constexpr std::array<std::string_view, joints> names {
        "arm", "arm.002", "arm.003", "arm.004", "turret_obj"
    };
    for (uint64_t row = 0; row < assembly->get_total_elements(); ++row) {
        for (size_t k = 0; k < joints; ++k) {
            if (assembly->placement(row)->name == names[k]) {
                arm[k] = row;
            }
        }
    }

    auto locus = std::make_shared<Nexus::Locus>(
        Kinesis::NavigationConfig {
            .initial_eye = glm::vec3(5.2F, 2.8F, 5.6F),
            .initial_target = glm::vec3(0.0F, 1.1F, 0.4F),
            .fov_radians = 0.68F,
            .near_plane = 0.05F,
            .far_plane = 80.0F,
        },
        1.0F, nullptr, nullptr);
    locus->set(Nexus::LocusControls { .aspect = 16.0F / 9.0F });

    present_realization(rover, [window](const Kriya::MeshAssemblyRealizedPart&, size_t) {
        return Portal::Graphics::RenderConfig {
            .target_window = window, .fragment_shader = "reader.frag.spv"
        };
    });
    for (const auto& part : rover->parts()) {
        if (part.network_buffer) {
            locus->add_view_target(part.network_buffer->get_render_processor());
        }
    }

    auto& hand = make_persistent(Hand {});
    auto& transport = make_persistent(Transport {});

    const auto own_movement = [arm, &hand](
        std::span<glm::mat4> locals, const Kriya::FrameContext&) {
        for (size_t k = 0; k < joints; ++k) {
            locals[arm[k]] = locals[arm[k]] * glm::mat4_cast(hand.now[k]);
        }
    };
    const auto [from, to] = motion->extent();
    auto reflow = store(
        Kriya::MotionReflowBuilder::sampling(motion, rover->placement_sink(), 0.0, get_scheduler())
            .operation(Kriya::placement_edit(assembly, own_movement))
            .course({ .in = from, .out = to, .edge = Kriya::CourseEdge::PingPong })
            .start());
    const auto course = reflow->courses().front();
    course->speed(transport.pace);

    const Kinesis::Lattice3D air {
        .resolution = { 80U, 52U, 92U },
        .bounds = { .min = { -2.6F, 0.0F, -2.6F }, .max = { 2.6F, 3.4F, 3.4F } },
    };
    auto volume = vega.VolumeGridBuffer(air);
    const auto velocity = volume->declare_vector("velocity");
    const auto divergence = volume->declare_scratch("divergence");
    const auto pressure = volume->declare_scalar("pressure");
    const auto density = volume->declare_scalar("density");
    volume | Graphics;

    const Kinesis::SpatialField nothing { [](glm::vec3) { return 0.0F; } };
    volume->seed(velocity, Kinesis::VectorField { [](glm::vec3) { return glm::vec3(0.0F); } });
    volume->seed(pressure, nothing);
    volume->seed(density, nothing);

    auto& stirring = make_persistent(std::vector<glm::vec4>(2 * stirrers));
    const std::array stages {
        volume->influx(velocity, {}, "drag.comp.spv"),
        volume->influx(density, {}, "smoke.comp.spv"),
    };
    for (const auto& stage : stages) {
        stage->add_binding("stirrers", { 0, 4 });
        stage->feed("stirrers", [&stirring] { return Kakshya::DataVariant(stirring); });
    }
    volume->setup_flow({
        .velocity = velocity,
        .divergence = divergence,
        .pressure = pressure,
        .jacobi_iterations = 24,
        .carried = { { density, 0.994F } },
    });

    auto smoke = std::make_shared<Buffers::RaymarchBuffer>(
                     air,
                     [volume] { return volume->read_handle("density"); },
                     volume->get_field_bytes("density"))
        | Graphics;
    smoke->setup_rendering({ .target_window = window });
    smoke->march_processor()->configure({ .density_scale = 1.4F,
        .absorption = 4.5F,
        .emission = 0.8F,
        .cool = { 0.25F, 0.55F, 0.95F },
        .hot = { 0.95F, 0.55F, 0.22F },
        .threshold = 0.01F });
    smoke->get_render_processor()->set_view_cell(
        locus->view(), false, Portal::Graphics::CullMode::FRONT);

    std::vector<Part> parts;
    for (uint64_t row = 0; row < assembly->get_total_elements(); ++row) {
        const auto [buffer, slot] = Nexus::StateOrchestrator::buffer_of(rover, row);
        if (buffer) {
            const auto placement = Nexus::StateOrchestrator::placement_from(buffer, slot);
            parts.push_back({ .placement = placement, .last = {} });
        }
    }

    auto wake = std::make_shared<Nexus::Agent>();
    wake->add_influence<std::vector<glm::vec4>>([parts](const Nexus::InfluenceContext&) mutable {
            std::vector<Stirrer> moving;
            for (auto& part : parts) {
                const auto at = Nexus::quantity_value<glm::vec3>(part.placement().position);
                if (!at) {
                    continue;
                }
                const glm::vec3 going = (*at - part.last.value_or(*at)) * 60.0F;
                const float speed = glm::length(going);
                part.last = *at;
                if (speed > 0.02F && speed < 2.0F) {
                    moving.push_back({ .at_radius = glm::vec4(*at, 0.11F),
                        .velocity_rate = glm::vec4(going * 2.0F, std::min(5.0F, speed * 20.0F)) });
                }
            }
            std::ranges::sort(
                moving, std::greater {}, [](const Stirrer& s) { return s.velocity_rate.w; });

            std::vector<glm::vec4> packed(2 * stirrers);
            for (size_t i = 0; i < std::min(moving.size(), stirrers); ++i) {
                packed[2 * i] = moving[i].at_radius;
                packed[2 * i + 1] = moving[i].velocity_rate;
            }
            return packed;
        })
        ->add_target([&stirring](const std::vector<glm::vec4>& packed) { stirring = packed; });
    fabric->wire(wake).finalise();
    fabric->wire(locus).every(1.0 / 60.0, Vruta::ProcessingToken::FRAME_ACCURATE).finalise();

    const auto reach = [&hand, window](const Nexus::InfluenceContext& ctx) {
        const auto& state = window->get_state();
        if (ctx.input && ctx.input->type == Core::WindowEventType::MOUSE_BUTTON_PRESSED) {
            hand.pressed = *ctx.cursor_pos;
            hand.take.clear();
            hand.now = still();
        } else if (hand.pressed) {
            const glm::vec2 size(state.current_width, state.current_height);
            hand.now = gesture_at((*ctx.cursor_pos - *hand.pressed) / size);
        }
    };
    fabric->wire(std::make_shared<Nexus::Emitter>(reach))
        .on(window, IO::MouseButtons::Left)
        .on(window, IO::MouseButtons::Left, true, [&hand](double, double) {
            hand.pressed.reset();
            hand.at = 0;
        })
        .finalise();

    const auto keep_time = [&transport, course](const Nexus::InfluenceContext& ctx) {
        using Pressed = Core::WindowEvent::KeyData;
        const auto* key = ctx.input ? std::get_if<Pressed>(&ctx.input->data) : nullptr;
        if (!key) {
            return;
        }
        switch (key->key) {
        case std::to_underlying(IO::Keys::Up):
            transport.pace *= 1.5;
            break;
        case std::to_underlying(IO::Keys::Down):
            transport.pace /= 1.5;
            break;
        case std::to_underlying(IO::Keys::R):
            transport.pace = -transport.pace;
            break;
        case std::to_underlying(IO::Keys::Space):
            transport.held = !transport.held;
            break;
        default:
            break;
        }
        course->speed(transport.held ? 0.0 : transport.pace);
    };
    fabric->wire(std::make_shared<Nexus::Emitter>(keep_time))
        .on(window, IO::Keys::Up)
        .on(window, IO::Keys::Down)
        .on(window, IO::Keys::R)
        .on(window, IO::Keys::Space)
        .finalise();

    const auto step = [locus](const Nexus::InfluenceContext& ctx) {
        using Pressed = Core::WindowEvent::KeyData;
        const auto* key = ctx.input ? std::get_if<Pressed>(&ctx.input->data) : nullptr;
        if (!key) {
            return;
        }
        auto& nav = locus->nav();
        switch (key->key) {
        case std::to_underlying(IO::Keys::W):
            nav.forward_held = true;
            break;
        case std::to_underlying(IO::Keys::S):
            nav.back_held = true;
            break;
        case std::to_underlying(IO::Keys::A):
            nav.left_held = true;
            break;
        case std::to_underlying(IO::Keys::D):
            nav.right_held = true;
            break;
        case std::to_underlying(IO::Keys::Q):
            nav.up_held = true;
            break;
        case std::to_underlying(IO::Keys::E):
            nav.down_held = true;
            break;
        default:
            break;
        }
    };
    fabric->wire(std::make_shared<Nexus::Emitter>(step))
        .on(window, IO::Keys::W, true, [locus] { locus->nav().forward_held = false; })
        .on(window, IO::Keys::S, true, [locus] { locus->nav().back_held = false; })
        .on(window, IO::Keys::A, true, [locus] { locus->nav().left_held = false; })
        .on(window, IO::Keys::D, true, [locus] { locus->nav().right_held = false; })
        .on(window, IO::Keys::Q, true, [locus] { locus->nav().up_held = false; })
        .on(window, IO::Keys::E, true, [locus] { locus->nav().down_held = false; })
        .finalise();

    const auto look = [locus](const Nexus::InfluenceContext& ctx) {
        auto& nav = locus->nav();
        if (!nav.first_mouse) {
            const glm::vec2 moved = *ctx.cursor_pos - glm::vec2(nav.last_x, nav.last_y);
            Kinesis::apply_mouse_delta(nav, moved.x, -moved.y);
        }
        nav.first_mouse = false;
        nav.last_x = ctx.cursor_pos->x;
        nav.last_y = ctx.cursor_pos->y;
    };
    fabric->wire(std::make_shared<Nexus::Emitter>(look))
        .on(window, IO::MouseButtons::Right, true,
            [locus](double, double) { locus->nav().first_mouse = true; })
        .on_scroll(window, [locus](double, double ticks) {
            Kinesis::apply_scroll(locus->nav(), ticks);
        })
        .finalise();

    const auto replay = [&hand, &transport](const Nexus::InfluenceContext&) {
        if (hand.pressed) {
            hand.take.push_back(hand.now);
        } else if (!hand.take.empty() && !transport.held) {
            const size_t length = hand.take.size();
            hand.at = (hand.at + (transport.pace < 0.0 ? length - 1 : 1)) % length;
            hand.now = hand.take[hand.at];
        }
    };
    fabric->wire(std::make_shared<Nexus::Emitter>(replay))
        .every(1.0 / 60.0, Vruta::ProcessingToken::FRAME_ACCURATE)
        .finalise();

    tapestry->commit_every();
    window->show();
}
