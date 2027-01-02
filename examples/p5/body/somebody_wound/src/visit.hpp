#pragma once

#include "space.hpp"

/** Your side of it: where your hand is, and where you are. */

/** @brief How the visit goes. */
constexpr struct {
    float leg = 7.5F; ///< seconds from one stand to the next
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
    glm::vec3 pointed { 0.0F, 1.0F, 0.0F }; ///< where it pointed before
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
        // The next thread is near you and far away for the body. So it is your hand that is quick or slow.
        // And to arrive is not a blow.
        const bool arrives = pointed == glm::vec3(0.0F, 1.0F, 0.0F);
        const float went = arrives ? 0.0F : glm::distance(points, pointed) * glm::length(eye) / seconds;
        speed = std::lerp(speed, went, 0.5F);
        pointed = points;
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

    /** @brief The nearest thread, as the body knows it: a way out of its middle, and how far along that. */
    [[nodiscard]] static glm::vec3 nearest(const glm::vec3& place)
    {
        const float turn = std::atan2(place.y, place.x);
        const glm::vec2 cut { glm::length(glm::vec2(place)) - Fields::ring, place.z };
        glm::vec3 best { 100.0F };
        for (int n = 0; n < 6; ++n) {
            const float along = turn + glm::two_pi<float>() * float(n / 3);
            const float which = float(n % 3);
            const auto off = cut - Fields::middle(glm::vec4(along, which, 0.0F, 0.0F));
            const float out = glm::length(off) / Fields::thread;
            if (out >= glm::length(best))
                continue;
            const float side = std::atan2(off.y, off.x);
            const float whole = (along + 2.0F * glm::two_pi<float>() * which) / 6.0F + 0.35F * std::cos(side);
            const float up = 1.1F * std::sin(side);
            best = glm::vec3(std::cos(up) * std::cos(whole), std::sin(up), std::cos(up) * std::sin(whole)) * out;
        }
        return best;
    }

    /** @brief Follows the pointer until it meets the thread, where that is when it is whole. */
    void reach()
    {
        float away = 0.0F;
        for (int k = 0; k < 240 && away < 12.0F; ++k) {
            const auto there = nearest(eye + points * away);
            const float off = glm::length(there) - 0.92F;
            if (off < 0.01F) {
                hand = there;
                return;
            }
            away += std::min(off * 0.05F, 0.7F);
        }
        hand = nowhere;
    }
};
