#include "evening.hpp"

void settings()
{
    Config::get_global_stream_info().buffer_size = 128;
}

/** @brief Two ears, and everything that rings between them. */
void hear(Evening& evening)
{
    attach_quick_process([&evening](const std::shared_ptr<Buffers::AudioBuffer>& left) {
        evening.gamelan.hear(left->get_data().size());
        left->get_data() = evening.gamelan.ears[0];
    }, vega.AudioBuffer() | Audio[0]);

    attach_quick_process([&evening](const std::shared_ptr<Buffers::AudioBuffer>& right) {
        auto& heard = evening.gamelan.ears[1];
        std::ranges::copy_n(heard.begin(), std::min(heard.size(), right->get_data().size()),
            right->get_data().begin());
    }, vega.AudioBuffer() | Audio[1]);
}

/** @brief Your hand on the floor, on a key, or on the keyboard. */
void follow(std::shared_ptr<Core::Window> window, Evening& evening)
{
    const auto place = [window](double x, double y) {
        return glm::vec2(normalize_coords_aspect(x, y, window));
    };
    on_mouse_move(window,
        [&evening, place](double x, double y) { evening.under = key_at(place(x, y)); });
    on_mouse_drag(
        window, IO::MouseButtons::Left,
        [&evening, place](double x, double y) {
            if (evening.held) {
                evening.leads_from(place(x, y));
            }
        },
        [&evening, place](double x, double y) { evening.presses(place(x, y)); },
        [&evening](double, double) { evening.held = false; });
    on_key_pressed(window, IO::Keys::T, [&evening] { evening.other_set(); });
    on_key_pressed(window, IO::Keys::Space, [&evening] { evening.begins(); });
}

/**
 * @brief A gamelan that follows you.
 *
 * It begins by itself and leads itself. Press on the floor and drag, and you lead: to the right
 * the line opens, to the left it closes. Press on a key and it is struck. T tunes everything to
 * the other set. Space begins again.
 */
void compose()
{
    auto window = create_window({ .title = "To the gong", .width = 1280, .height = 720 });
    window->show();

    auto& evening = make_persistent<Evening>();
    hear(evening);
    follow(window, evening);
    evening.begins();

    auto& picture = make_persistent<Picture>(window);
    schedule_metro(1.0 / 60.0,
        [&] { picture.show(evening.gamelan, evening.under, 1.0F / 60.0F); },
        "picture", Vruta::ProcessingToken::FRAME_ACCURATE);
}
