#pragma once

#include "stage.hpp"

/** Puts the visitor into a Fabric of the past. What they do there is felt in the present. */
void visit(Nexus::Fabric& before, Scene& scene, Visitor& visitor)
{
    constexpr double pace = 1.0 / 12.0;
    const auto nothing = [](const Nexus::InfluenceContext&) { };

    before.wire(std::make_shared<Nexus::Emitter>(nothing))
        .position_from([&scene] { return glm::vec3(scene.then.ball, 0.0F); })
        .finalise();

    auto walker = std::make_shared<Nexus::Agent>(
        1.1F,
        [&scene, &visitor](const Nexus::PerceptionContext& near) {
            if (near.spatial_results.size() > 1) { // the first is the visitor
                visitor.startle();
            }
            visitor.walk_on(scene.then, pace);
        },
        nothing);
    walker
        ->add_influence<glm::vec2>([&visitor](const Nexus::InfluenceContext&) {
            return glm::vec2(visitor.stamps, visitor.at.x);
        })
        ->add_target([&scene](const glm::vec2& stamp) { scene.stamp = stamp; });
    before.wire(walker)
        .position_from([&visitor] { return glm::vec3(visitor.at + glm::vec2(0.0F, 0.9F), 0.0F); })
        .every(pace, Vruta::ProcessingToken::FRAME_ACCURATE)
        .finalise();
}

/** A hand that can take the ball out of the air, and throw it. */
void reach(Nexus::Fabric& here, const std::shared_ptr<Core::Window>& window, Scene& scene)
{
    auto hand
        = std::make_shared<Nexus::Emitter>([&scene, window](const Nexus::InfluenceContext& by) {
              if (!by.cursor_pos) {
                  return;
              }
              const glm::vec2 at = normalize_coords(by.cursor_pos->x, by.cursor_pos->y, window);
              scene.hand = 0.5F * (at + 1.0F) * glm::vec2(page.wide, page.high);
              const float away = glm::distance(scene.hand.load(), scene.now.get().ball);
              scene.held = scene.held || away < 1.0F;
          });
    here.wire(hand)
        .on(window, IO::MouseButtons::Left)
        .on(window, IO::MouseButtons::Left, true, [&scene](double, double) { scene.held = false; })
        .finalise();
}

/** 1, 2 and 3 favour then, now and not yet. Space holds the turns, or lets them go on. */
void favour(Nexus::Fabric& here, const std::shared_ptr<Core::Window>& window, Stage& stage)
{
    const std::array keys { IO::Keys::N1, IO::Keys::N2, IO::Keys::N3 };
    for (int i = 0; i < 3; ++i) {
        here.wire(
                std::make_shared<Nexus::Emitter>([&stage, i](const auto&) { stage.favoured = i; }))
            .on(window, keys[i])
            .finalise();
    }
    here.wire(std::make_shared<Nexus::Emitter>(
                  [&stage](const auto&) { stage.turning = !stage.turning; }))
        .on(window, IO::Keys::Space)
        .finalise();
}

void settings() { }

/**
 * @brief What was, what is and what may be, in one place.
 *
 * The three take turns at being strong, and a weak one wears out. Drag the ball and let go of it.
 */
void compose()
{
    auto window = create_window({ .title = "Before and after", .width = 1280, .height = 720 });
    window->show();
    auto& scene = make_persistent<Scene>();
    auto& stage = make_persistent<Stage>(window);

    // Now, then and each future are Fabrics of their own. The same beings live in more than one.
    auto here = store(create_fabric("now"));
    inhabit(*here, [&scene] { return scene.now.get(); }, [&scene] { scene.met = true; });
    here->commit_every();
    auto before = store(create_fabric("then"));
    visit(*before, scene, stage.visitor);
    before->commit_every();
    for (int i = 0; i < 5; ++i) {
        scene.futures.push_back(
            std::make_unique<Future>(create_fabric(std::format("future {}", i))));
    }

    schedule_metro(1.0 / life.steps, live(scene), "now");
    schedule_task("ahead", ahead(get_scheduler()->add_worker("ahead"), scene));
    schedule_metro(
        stage.passed, [&] { stage.picture(scene); }, "picture",
        Vruta::ProcessingToken::FRAME_ACCURATE);

    // Whoever stands by waits for the string to break.
    make_persistent<Kriya::EventChain>(
        get_scheduler(), "stand by", Vruta::ProcessingToken::CONDITIONAL)
        .on_worker(get_scheduler()->add_worker("stand by"))
        .when([&scene] { return scene.broken.load(); }, [&scene] { take_over(scene); })
        .wait(0.3)
        .forever()
        .start();

    reach(*here, window, scene);
    favour(*here, window, stage);
}
