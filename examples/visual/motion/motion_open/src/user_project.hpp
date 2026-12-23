#pragma once

#include "MayaFlux/MayaFlux.hpp"

void settings()
{
}

/**
 * @brief One authored motion read by five courses at once, each posing its own copy of the rover.
 *
 * Choose data/models/perseverance.glb. The copies begin as one rover, step apart to stand alone and
 * come back onto one another still reading different moments, over and over. One reads the motion
 * straight, one walks a phrase back and forth, one creeps over a short moment and two trail the
 * walker.
 */
void compose()
{
    constexpr size_t readers = 5;
    const std::array<glm::vec3, readers> stations { {
        { -2.5F, 0.0F, 1.4F },
        { 2.5F, 0.0F, 1.4F },
        { -4.7F, 0.0F, -2.9F },
        { 0.0F, 0.0F, -3.3F },
        { 4.7F, 0.0F, -2.9F },
    } };
    const glm::vec3 eye(0.0F, 7.2F, 10.4F);
    const glm::vec3 target(0.0F, 0.1F, -0.5F);
    const float shown = glm::radians(-41.0F);

    auto window = create_window({ "A motion as a place", 1280, 720 });
    auto orchestrator = create_orchestrator(create_tapestry());
    const auto [assembly, first, rows] = orchestrate_chosen_model(orchestrator);
    if (!first) {
        return;
    }

    Kakshya::MeshAssemblyMotion deployment { .name = "deployment", .channels = {} };
    for (const auto& part : assembly->get_data().motions) {
        const auto& channels = part.channels;
        deployment.channels.insert(deployment.channels.end(), channels.begin(), channels.end());
    }
    const auto whole = assembly->add_motion(std::move(deployment));
    if (!whole) {
        MF_PRINT("[walk] two motions move the same part\n");
        return;
    }

    const auto view = Kinesis::look_at_perspective(eye, target, 0.64F, 16.0F / 9.0F, 0.05F, 80.0F);
    const auto materials = first->parts().front().network_buffer->get_layer_table();
    auto& spread = make_persistent(0.0F);

    std::array<std::shared_ptr<Kriya::MeshAssemblyRealization>, readers> bodies { first };
    for (size_t i = 0; i < readers; ++i) {
        if (i > 0) {
            bodies[i] = Kriya::MeshAssemblyRealization::create(assembly);
            bodies[i]->bind_layer_table(materials);
        }
        present_realization(bodies[i], [window](const Kriya::MeshAssemblyRealizedPart&, size_t) {
            return Portal::Graphics::RenderConfig {
                .target_window = window, .fragment_shader = "reader.frag.spv"
            };
        });

        const glm::vec3 station = stations[i];
        const float yaw = shown + std::atan2(eye.x - station.x, eye.z - station.z);
        for (const auto& part : bodies[i]->parts()) {
            if (!part.network_buffer) {
                continue;
            }
            auto draw = part.network_buffer->get_render_processor();
            draw->set_specialization_constant(20, i);
            draw->set_view_transform(view);
            draw->set_geometry_transform_source([station, yaw, shown, &spread] {
                const float turn = glm::mix(shown, yaw, spread);
                return glm::translate(glm::mat4(1.0F), station * spread)
                    * glm::rotate(glm::mat4(1.0F), turn, glm::vec3(0.0F, 1.0F, 0.0F));
            });
        }
    }

    const auto [placing, deforming, streaming] = orchestrator->motion_from(first, *whole);
    store(placing);

    const auto straight = placing->courses().front()->setting();
    const auto reader = [&](size_t i) {
        return placing->add_route({ .course = straight, .sink = bodies[i]->placement_sink() });
    };
    const auto walker = reader(1);
    const auto creeper = reader(2);
    const auto near_trail = reader(3);
    const auto far_trail = reader(4);

    const double from = straight.in;
    const double length = straight.out - straight.in;
    const double phrase = 0.3 * length;

    schedule_metro(0.1, [=, ticks = 0, wandered = uint64_t {}]() mutable {
        if (++ticks == 30) {
            walker->range(from + 0.3 * length, from + 0.3 * length + phrase);
            walker->edge(Kriya::CourseEdge::PingPong);
            walker->speed(2.0);
            creeper->range(from + 0.65 * length, from + 0.75 * length);
            creeper->edge(Kriya::CourseEdge::PingPong);
            creeper->speed(0.5);
            near_trail->follow(walker, -0.07 * length);
            far_trail->follow(walker, -0.14 * length);
        }

        const uint64_t wanders = walker->crossings() / 3;
        if (ticks > 30 && wanders != wandered) {
            wandered = wanders;
            const double step = 0.3 * length + wanders * 0.23 * length;
            const double in = from + std::fmod(step, length - phrase);
            walker->range(in, in + phrase);
        }
    }, "walk", Vruta::ProcessingToken::FRAME_ACCURATE);

    schedule_metro(1.0 / 60.0, [&spread, ticks = 0]() mutable {
        const float seconds = std::fmod(++ticks / 60.0F, 22.0F);
        spread = glm::smoothstep(5.0F, 7.5F, seconds) - glm::smoothstep(16.0F, 18.5F, seconds);
    }, "apart", Vruta::ProcessingToken::FRAME_ACCURATE);

    window->show();
}
