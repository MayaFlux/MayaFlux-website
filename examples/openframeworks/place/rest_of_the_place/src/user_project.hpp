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
            visitor.walk_on(scene.past ? &scene.then : nullptr, pace, scene.steering.of(true));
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

/** Where the pointer is in the room. */
glm::vec2 in_room(double x, double y, const std::shared_ptr<Core::Window>& window)
{
    const glm::vec2 at = normalize_coords(x, y, window);
    return 0.5F * (at + 1.0F) * glm::vec2(page.wide, page.high);
}

/** Whether a hand is on somebody who stands at a place. */
bool on_body(const glm::vec2& hand, const glm::vec2& feet)
{
    return glm::distance(hand, feet + glm::vec2(0.0F, 0.9F)) < 0.9F;
}

/** What the hand has pressed on: somebody, the string that was, or the trail of a future. */
void take(Scene& scene, const World& now, const glm::vec2& at)
{
    if (on_body(at, now.figure.at)) {
        scene.holds = Scene::FIGURE;
        return;
    }
    if (on_body(at, scene.visitor_at)) {
        scene.holds = Scene::VISITOR;
        return;
    }
    const double shown = scene.shown;
    const auto then = scene.gaps.has(shown) ? nullptr : scene.kept->sample(shown);
    if (then && at.x > room.left && at.x < room.right
        && std::abs(at.y - then->height(at.x)) < 0.3F) {
        scene.holds = Scene::STRING;
        return;
    }
    const auto sight = scene.sight.read();
    for (size_t i = 0; sight && i < sight->futures.size(); ++i) {
        for (const auto& place : sight->futures[i].places) {
            const glm::vec2 body = place.figure + glm::vec2(0.0F, 0.9F);
            const float away = std::min(glm::distance(at, place.ball), glm::distance(at, body));
            if (place.time > now.time && away < 0.3F) {
                go_ahead(scene, *sight, i, place.time);
                return;
            }
        }
    }
}

/** A hand that can throw the ball, and carry things from one time into another. */
void reach(Nexus::Fabric& here, const std::shared_ptr<Core::Window>& window, Scene& scene)
{
    const auto move = [&scene, window](const Nexus::InfluenceContext& by) {
        if (!by.cursor_pos || window->get_event_source().pointer_claimed(0)) { // the panel has it
            return;
        }
        scene.hand = in_room(by.cursor_pos->x, by.cursor_pos->y, window);
        const World now = scene.now.get();
        const float away = glm::distance(scene.hand.load(), now.ball);
        if (scene.holds == Scene::NOTHING && away < 0.6F) {
            scene.held = true;
        }
        const bool pressed
            = by.input && by.input->type == Core::WindowEventType::MOUSE_BUTTON_PRESSED;
        if (pressed && !scene.held) {
            take(scene, now, scene.hand);
        }
    };
    const auto drop = [&scene, window](double x, double y) {
        const glm::vec2 at = in_room(x, y, window);
        const World now = scene.now.get();
        const auto had = scene.holds.exchange(Scene::NOTHING);
        scene.held = false;
        if ((had == Scene::FIGURE && on_body(at, scene.visitor_at))
            || (had == Scene::VISITOR && on_body(at, now.figure.at))) {
            scene.trade = true;
        }
        if (had == Scene::STRING && std::abs(at.y - now.height(at.x)) < 0.5F) {
            go_back(scene);
        }
    };
    here.wire(std::make_shared<Nexus::Emitter>(move))
        .on(window, IO::MouseButtons::Left)
        .on(window, IO::MouseButtons::Left, true, drop)
        .finalise();
}

/** The other button rubs: the string that is, the string that was, or the trail of a future. */
void rub(Nexus::Fabric& here, const std::shared_ptr<Core::Window>& window, Scene& scene)
{
    auto hand = std::make_shared<Nexus::Emitter>([&scene, window](
                                                     const Nexus::InfluenceContext& by) {
        if (!by.cursor_pos || window->get_event_source().pointer_claimed(0)) {
            return;
        }
        const glm::vec2 on = normalize_coords(by.cursor_pos->x, by.cursor_pos->y, window);
        const glm::vec2 at = 0.5F * (on + 1.0F) * glm::vec2(page.wide, page.high);
        const World now = scene.now.get();
        // Whichever string is nearer: the one that is, or the one that was.
        const auto near = [at](const World* world) {
            const bool string_there = world && at.x > room.left && at.x < room.right;
            return string_there ? std::abs(at.y - world->height(at.x)) : 99.0F;
        };
        const double shown = scene.shown;
        const auto kept = scene.gaps.has(shown) ? nullptr : scene.kept->sample(shown);
        const float to_now = near(&now), to_then = near(kept.get());
        for (int i = 0; i < 2; ++i) { // or a cliff, where the paint comes off
            const float along = at.x - (i == 0 ? 0.0F : room.right);
            if (along > 0.0F && along < cliff.wide && std::abs(at.y - room.top - 0.6F) < 0.8F) {
                scene.painters[i].rubbed = true;
            }
        }
        const bool on_string = std::min(to_now, to_then) < 0.5F;
        scene.rub = glm::vec2(on_string && to_now <= to_then ? 0.7F : 0.0F, at.x);
        for (int i = 0; i < 12 && on_string && to_then < to_now; ++i) {
            scene.gaps.rub_out(shown + 0.1 * i); // this moment, and the next second
        }

        const auto sight = scene.sight.read();
        for (size_t i = 0; !on_string && sight && i < sight->futures.size(); ++i) {
            for (const auto& place : sight->futures[i].places) {
                const glm::vec2 body = place.figure + glm::vec2(0.0F, 0.9F);
                const float away = std::min(glm::distance(at, place.ball), glm::distance(at, body));
                if (place.time > now.time && away < 0.35F) {
                    scene.reach[i] = 0.05F; // what is not seen looks safe
                    scene.holes[i] = at;
                }
            }
        }
    });
    here.wire(hand)
        .on(window, IO::MouseButtons::Right)
        .on(window, IO::MouseButtons::Right, true,
            [&scene](double, double) { scene.rub = glm::vec2(0.0F); })
        .finalise();
}

/** The keys that walk you about, and the one that changes who you are. */
void walk(Nexus::Fabric& here, const std::shared_ptr<Core::Window>& window, Steering& keys)
{
    const std::array<std::pair<IO::Keys, std::atomic<bool>*>, 5> held { std::pair { IO::Keys::Left,
                                                                            &keys.left },
        { IO::Keys::Right, &keys.right }, { IO::Keys::Down, &keys.waits },
        { IO::Keys::Up, &keys.leaps }, { IO::Keys::LShift, &keys.runs } };
    for (const auto& [key, down] : held) {
        here.wire(std::make_shared<Nexus::Emitter>([down](const auto&) { *down = true; }))
            .on(window, key, true, [down] { *down = false; })
            .finalise();
    }
    here.wire(std::make_shared<Nexus::Emitter>(
                  [&keys](const auto&) { keys.visitor = !keys.visitor; }))
        .on(window, IO::Keys::Tab)
        .finalise();
}

void settings() { }

/**
 * @brief What was, what is and what may be, among things that keep other kinds of time.
 *
 * The smoke only goes forward: go back, and it still shows what has happened. The stones are
 * painted by following light: rough at once, and clear when it has had the time. They give way
 * under a foot, and rub the paint off and nobody can stand there. The cells have no clock, and grow
 * when something else happens. Everything from before is here too: swap with the left button, rub
 * with the right one, walk with the keys, and take the three times by their handles.
 */
void compose()
{
    auto window = create_window({ .title = "The rest of the place", .width = 1400, .height = 630 });
    window->show();
    auto& scene = make_persistent<Scene>();
    auto& stage = make_persistent<Stage>(window, scene.gaps);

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
        life.picture, [&] { stage.picture(scene); }, "picture",
        Vruta::ProcessingToken::FRAME_ACCURATE);

    for (int i = 0; i < 2; ++i) {
        const auto name = std::format("stones {}", i);
        schedule_task(name, paint(get_scheduler()->add_worker(name), scene, i));
    }

    // The cells wait until something has happened, whatever it was.
    make_persistent<Kriya::EventChain>(
        get_scheduler(), "cells", Vruta::ProcessingToken::CONDITIONAL)
        .on_worker(get_scheduler()->add_worker("cells"))
        .when(
            [&scene, seen = 0]() mutable { return std::exchange(seen, scene.happened()) != seen; },
            [&scene] { scene.cells.grow(); })
        .forever()
        .start();

    // Whoever stands by waits for the string to break.
    make_persistent<Kriya::EventChain>(
        get_scheduler(), "stand by", Vruta::ProcessingToken::CONDITIONAL)
        .on_worker(get_scheduler()->add_worker("stand by"))
        .when([&scene] { return scene.broken.load(); }, [&scene] { take_over(scene); })
        .wait(0.3)
        .forever()
        .start();

    reach(*here, window, scene);
    rub(*here, window, scene);
    walk(*here, window, scene.steering);
}
