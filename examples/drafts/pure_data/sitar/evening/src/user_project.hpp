#include "picture.hpp"

void settings()
{
}

/**
 * @brief An evening out of one phrase.
 *
 * It begins by itself. Hold and move to take the reed: up is higher. What you say in one breath is
 * the phrase from then on, and when it is over, it begins a new evening. Space begins again.
 */
void compose()
{
    auto window = create_window({ .title = "An evening", .width = 1280, .height = 720 });
    window->show();

    auto& evening = make_persistent<Evening>();
    auto& picture = make_persistent<Picture>();
    picture.open(window);

    const auto move = [&evening, &picture, window](double x, double y) {
        evening.hand = picture.pitch(normalize_coords(x, y, window).y);
    };
    const auto start = [&evening, move](double x, double y) {
        move(x, y);
        evening.held = true;
    };
    const auto end = [&evening](double, double) { evening.held = false; };
    on_mouse_drag(window, IO::MouseButtons::Left, move, start, end);
    auto& again = make_persistent<std::atomic<bool>>(false);
    on_key_pressed(window, IO::Keys::Space, [&again] { again = true; });

    schedule_metro(0.01, [&] {
        if (again.exchange(false)) {
            evening.begin();
        }
        evening.go_on();
    }, "evening");
    schedule_metro(1.0 / 60.0, [&] { picture.show(evening, 1.0F / 60.0F); }, "picture",
        Vruta::ProcessingToken::FRAME_ACCURATE);
}
