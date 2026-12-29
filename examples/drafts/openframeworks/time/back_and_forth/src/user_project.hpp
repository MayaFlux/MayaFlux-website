#pragma once

#include "mouths.hpp"
#include "picture.hpp"

void settings() { }

/**
 * @brief Back and forth.
 *
 * The five who count, and a picture of them that is bent by how long it feels to each. They follow
 * the bend with their words and pauses, and are heard, and that bends it again.
 *
 * 1 nobody minds the others, 2 all together, 3 one after the other, 4 the first to reach ten wins,
 * 5 whoever is overtaken starts again, 6 two race and three wait for the winner.
 */
void compose()
{
    auto window = create_window({ .title = "Back and forth", .width = 1280, .height = 720 });
    window->show();

    auto& count = make_persistent<Count>();
    auto& mouths = make_persistent<Mouths>();
    auto& heard = make_persistent<Ear>();
    auto& felt = make_persistent<Fold>();
    auto& picture = make_persistent<Picture>(window);

    mouths.open();
    count.say = [&mouths](int who, int number) { mouths.say(who, number); };
    count.hush = [&mouths](int who) { mouths.say(who, crowd.numbers); };
    for (int i = 0; i < crowd.voices; ++i) {
        schedule_task(std::format("voice {}", i), counts(count, i));
    }

    schedule_metro(ear.step, [&] {
        std::array<double, crowd.voices> levels {};
        std::ranges::transform(mouths.loud, levels.begin(), [](auto& loud) { return 9.0 * loud; });
        heard.hear(levels);
        felt.feel(heard);
        for (int i = 0; i < crowd.voices; ++i) {
            count.stretch[i] = felt.stretch(i);
            mouths.speed[i] = 1.0 / felt.stretch(i);
        }
        picture.show(heard, felt, mouths.hiss);
    },
        "ear", Vruta::ProcessingToken::FRAME_ACCURATE);

    const std::array keys { IO::Keys::N1, IO::Keys::N2, IO::Keys::N3, IO::Keys::N4, IO::Keys::N5,
        IO::Keys::N6 };
    const std::array ties { Ties::NONE, Ties::TOGETHER, Ties::HAND_ON, Ties::FIRST_WINS,
        Ties::OVERTAKEN, Ties::NESTED };
    for (size_t i = 0; i < keys.size(); ++i) {
        on_key_pressed(window, keys[i], [&count, tie = ties[i]] { count.wanted = tie; });
    }
}
