#pragma once

#include "stage.hpp"

/** A chain of cues on the clock of the picture. */
Kriya::EventChain& cues(const std::string& name)
{
    return make_persistent<Kriya::EventChain>(
        get_scheduler(), name, Vruta::ProcessingToken::FRAME_ACCURATE);
}

/** The one you were takes over when you are lost. */
void stand_by(Scene& scene, Stage& stage)
{
    cues("stand by")
        .when([&scene] { return scene.now.get().lost() && !scene.still; },
            [&scene, &stage] {
                scene.still = true;
                stage.rescuing = true;
            })
        .then([] { note(330.0F, 0.06, 0.25); }, 0.4)
        .then([] { note(495.0F, 0.06, 0.4); }, 0.35)
        .then(
            [&scene, &stage] {
                scene.spare.set(stage.echo.goes_on(scene.now.get().time));
                scene.follow.set({});
                scene.take_over = true;
            },
            0.65)
        .then(
            [&scene, &stage] {
                stage.echo.spend();
                stage.rescuing = false;
                scene.still = false;
            },
            0.05)
        .forever()
        .start();
}

/** What comes, and when. Each of the three times comes in once you have made it happen. */
void tell(Scene& scene, Stage& stage)
{
    const auto clear = [&scene] { return scene.clear(); };
    const auto light = [&scene] { scene.send = Scene::LIGHT; };
    const auto heavy = [&scene] { scene.send = Scene::HEAVY; };
    const auto out_on_it = [&scene] {
        const float x = scene.now.get().person.at.x;
        return scene.clear() && x > 6.0F && x < 10.0F;
    };
    // The first balls are sent again until they have led to a choice, wherever you went.
    const auto until_seen = [&scene](int looks) {
        return [&scene, looks, wait = 0]() mutable {
            if (!scene.clear() || --wait > 0) {
                return false;
            }
            if (scene.looks < looks) {
                scene.send = Scene::LIGHT;
                wait = 60;
            }
            return scene.looks >= looks;
        };
    };

    auto& later = cues("later");
    later.wait(6.0).when(clear, light).wait(1.0);
    later.when(clear, {}).wait(1.0).when(clear, light).wait(1.0);
    later.when(clear, {}).wait(5.0).when(out_on_it, heavy).wait(1.0);
    later.when(clear, {}).forever();

    auto& first = cues("first");
    first.when(
        [&scene, &stage] {
            const World now = scene.now.get();
            const bool moved = now.person.walked > 2.5F && stage.used[0] && now.time > 4.0;
            return moved || now.time > 9.0;
        },
        [&stage] { stage.echo.wanted = true; });
    first.wait(8.0).when(until_seen(1), {});
    first.wait(4.0).when(until_seen(2), {});
    first.wait(4.0).when(out_on_it, heavy).wait(1.0);
    first.when(clear, [&later] { later.start(); }).start();
}

/** The keys. One that was down already when everything stopped does not choose. */
void listen(Nexus::Fabric& here, const std::shared_ptr<Core::Window>& window, Scene& scene)
{
    const auto press = [&scene](std::atomic<bool>& down, int choice) {
        if (!down.exchange(true) && scene.choosing) {
            scene.choice = choice;
        }
    };
    auto keys
        = std::make_shared<Nexus::Emitter>([&scene, press](const Nexus::InfluenceContext& by) {
              const auto* key
                  = by.input ? std::get_if<Core::WindowEvent::KeyData>(&by.input->data) : nullptr;
              if (!key) {
                  return;
              }
              switch (IO::Keys { key->key }) {
              case IO::Keys::Left:
                  return press(scene.left, 1);
              case IO::Keys::Right:
                  return press(scene.right, 2);
              case IO::Keys::Up:
                  return press(scene.up, 3);
              default:
                  return;
              }
          });
    here.wire(keys)
        .on(window, IO::Keys::Left, true, [&scene] { scene.left = false; })
        .on(window, IO::Keys::Right, true, [&scene] { scene.right = false; })
        .on(window, IO::Keys::Up, true, [&scene] { scene.up = false; })
        .finalise();
}

void settings() { }

/**
 * @brief One person, three times.
 *
 * Left and right walk and up leaps. A while later the one you were does it again beside you, and
 * the string feels it. When a ball is about to reach you everything stops, and you see what comes
 * of each thing you could do. A key picks one. If the string breaks, the one you were goes on as
 * you.
 */
void compose()
{
    auto window
        = create_window({ .title = "One person, three times", .width = 1280, .height = 720 });
    window->show();
    auto& scene = make_persistent<Scene>();
    auto& stage = make_persistent<Stage>(window);

    // The present and each future are Fabrics of their own, with the same two in them.
    auto here = store(create_fabric("now"));
    inhabit(*here, [&scene] { return scene.now.get(); }, [&scene] { scene.met = true; });
    here->commit_every();
    for (int i = 0; i < 4; ++i) {
        scene.futures.push_back(
            std::make_unique<Future>(create_fabric(std::format("future {}", i))));
    }

    schedule_metro(1.0 / life.steps, live(scene), "now");
    schedule_task("ahead", ahead(get_scheduler()->add_worker("ahead"), scene));
    schedule_metro(
        life.picture, [&] { stage.picture(scene); }, "picture",
        Vruta::ProcessingToken::FRAME_ACCURATE);

    stand_by(scene, stage);
    tell(scene, stage);
    listen(*here, window, scene);
}
