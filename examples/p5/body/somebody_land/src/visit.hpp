#pragma once

#include "space.hpp"

/** Your side of it: where your hand is, and where you are. */

/** @brief How the visit goes. */
constexpr struct {
    float leg = 9.0F; ///< seconds from one stand to the next
    float ease = 1.1F; ///< how softly you walk
    float angle = 1.05F; ///< how wide you see
} pace;

/** @brief Goes part of the way from one value to another, as much as fits in this time. */
template <typename T>
T towards(const T& from, const T& to, float speed, float seconds)
{
    return from + (to - from) * (1.0F - std::exp(-speed * seconds));
}

/** @brief Your hand, when it is on nothing. */
constexpr glm::vec3 nowhere { 4.0F, 0.0F, 0.0F };

struct Visit {
    float now = 0.0F;
    float along = 0.0F; ///< how far along the way
    bool led = true; ///< nobody has scrolled yet
    glm::vec3 eye = way.front().from;
    glm::vec3 sees = way.front().to;
    glm::vec3 hand = nowhere;
    glm::vec3 before = nowhere;
    glm::vec3 points { 0.0F, 1.0F, 0.0F }; ///< which way the pointer points
    float speed = 0.0F;

    /** @brief Walk on, or back. From the first time on, you lead. */
    void walk(float steps)
    {
        led = false;
        along += steps;
    }

    void go_on(float seconds)
    {
        now += seconds;
        if (led)
            along += seconds / pace.leg;
        along = std::clamp(along, 0.0F, way.size() - 1.001F);

        const auto& here = way[size_t(along)];
        const auto& next = way[size_t(along) + 1];
        const float part = along - std::floor(along);
        eye = towards(eye, glm::mix(here.from, next.from, part), pace.ease, seconds);
        sees = towards(sees, glm::mix(here.to, next.to, part), pace.ease, seconds);

        reach();
        // To arrive is not a blow.
        const bool arrives = before == nowhere || hand == nowhere;
        speed = arrives ? 0.0F : std::lerp(speed, glm::distance(hand, before) / seconds, 0.5F);
        before = hand;
    }

    /** @brief Which way you look, and how wide you see. */
    [[nodiscard]] glm::vec4 ahead() const
    {
        return { glm::normalize(sees - eye), std::tan(pace.angle * 0.5F) };
    }

    [[nodiscard]] Kinesis::ViewTransform view(const std::shared_ptr<Core::Window>& window) const
    {
        return Kinesis::look_at_perspective(eye, sees, pace.angle, aspect_ratio(window), 0.02F, 40.0F);
    }

    void point_at(double x, double y, const std::shared_ptr<Core::Window>& window)
    {
        const auto& state = window->get_state();
        const auto ray = Kinesis::screen_to_ray(x, y, state.current_width, state.current_height, view(window));
        points = ray.direction;
    }

    /** @brief Follows the pointer until it meets the skin. The same line that places the points says where that is. */
    void reach()
    {
        float away = 0.0F;
        for (int k = 0; k < 60 && away < 12.0F; ++k) {
            const auto there = Fields::space(eye + points * away);
            const float off = glm::length(there) - 0.92F;
            if (off < 0.01F) {
                hand = there;
                return;
            }
            away += std::min(off * 0.65F, 0.7F);
        }
        hand = nowhere;
    }
};
