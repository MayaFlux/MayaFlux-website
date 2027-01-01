#pragma once

#include "mark.hpp"

/** Your hand, and the mark it makes. */

/** @brief The mark that is there before you have made one. */
inline std::vector<glm::vec3> first_mark()
{
    return { { -0.42F, -0.95F, 0.012F }, { -0.50F, -0.45F, 0.070F }, { -0.46F, 0.15F, 0.100F }, { -0.22F, 0.68F, 0.092F },
        { 0.18F, 0.90F, 0.070F }, { 0.50F, 0.70F, 0.052F }, { 0.52F, 0.38F, 0.034F }, { 0.34F, 0.24F, 0.004F } };
}

struct Hand {
    Stroke stroke = stroke_of(first_mark());
    Made mark = made_of(stroke.line);
    std::vector<glm::vec3> went;
    glm::vec2 at { 0.0F }; ///< in half heights of the window, from its middle
    bool down = false;
    bool fresh = true; ///< the card has not seen it yet
    bool yours = false;

    void press()
    {
        down = true;
        went.clear();
    }

    /** @brief Keeps where the hand is. Slow is wide, and quick is thin. */
    void go_on(float seconds)
    {
        if (!down || (!went.empty() && glm::distance(at, glm::vec2(went.back())) < 0.008F))
            return;
        const float speed = went.empty() ? 0.0F : glm::distance(at, glm::vec2(went.back())) / seconds;
        const float wide = glm::mix(0.115F, 0.022F, glm::smoothstep(0.3F, 4.0F, speed));
        went.emplace_back(at, went.empty() ? 0.012F : glm::mix(went.back().z, wide, 0.3F));
        fresh = went.size() > 3;
    }

    /** @brief The stroke is made. True when there is enough of it to go on with. */
    bool lift()
    {
        down = false;
        fresh = true;
        if (went.size() < 8)
            return false;
        went.back().z = 0.004F;
        auto made_now = stroke_of(went);
        if (made_now.drawn_size < 0.25F)
            return false;
        stroke = std::move(made_now);
        mark = made_of(stroke.line);
        yours = true;
        return true;
    }

    /** @brief What the card is given: the parts first, and then the line. */
    void tell(std::vector<glm::vec4>& state)
    {
        const bool drawing = down && went.size() > 3;
        const auto now = drawing ? stroke_of(went) : stroke;
        for (uint32_t k = 0; k < made.many; ++k) {
            const auto& [turned, moved] = mark.parts[k];
            state[k] = { turned.real(), turned.imag(), moved.real(), moved.imag() };
        }
        for (uint32_t n = 0; n < made.steps; ++n) {
            const auto& m = now.line[n];
            state[made.many + n] = drawing
                ? glm::vec4(m.at * now.drawn_size + now.drawn_at, m.wide * now.drawn_size, m.hurry)
                : glm::vec4(m.at, m.wide, m.hurry);
        }
        fresh = false;
    }
};

/** @brief Puts a hand on a window. */
inline void listen(Hand& hand, const std::shared_ptr<Core::Window>& window, std::function<void(bool)> changed)
{
    const auto place = [&hand, window](double x, double y) {
        const auto p = normalize_coords(x, y, window);
        hand.at = { p.x * aspect_ratio(window), p.y };
    };
    on_mouse_move(window, place);
    on_mouse_pressed(window, IO::MouseButtons::Left, [&hand, place, changed](double x, double y) {
        place(x, y);
        hand.press();
        changed(false); });
    on_mouse_released(window, IO::MouseButtons::Left, [&hand, changed](double, double) { changed(hand.lift()); });
}
