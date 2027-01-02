#pragma once

/** Your side of it: where your hand is over the town, and where you are in it. */

/** @brief A place to stand, and what to look at from there. */
struct Stand {
    glm::vec3 from;
    glm::vec3 to;
    float takes; ///< seconds until you are at the next one
};

/** @brief Where you go. One house is one wide, and a floor is 0.14. */
const std::vector<Stand> way {
    { { 3.50F, 2.87F, -0.17F }, { 3.50F, 2.87F, -1.00F }, 3.5F },
    { { 3.46F, 2.89F, 0.02F }, { 3.50F, 2.86F, -1.00F }, 2.5F },
    { { 1.80F, 4.00F, 1.40F }, { 3.20F, 2.40F, -1.20F }, 3.0F },
    { { -9.0F, 7.60F, 7.50F }, { 3.00F, 0.60F, -3.00F }, 12.0F },
    { { -11.0F, 6.20F, 3.00F }, { 2.00F, 0.40F, -0.50F }, 4.0F },
    { { -7.0F, 1.40F, 0.00F }, { 2.00F, 1.10F, 0.00F }, 7.0F },
    { { 2.50F, 2.50F, 0.06F }, { 4.00F, 2.80F, -0.50F }, 3.0F },
    { { 3.50F, 2.87F, -0.14F }, { 3.50F, 2.87F, -1.00F }, 3.0F },
};

/** @brief How the visit goes. */
constexpr struct {
    float ease = 1.3F; ///< how softly you walk
    float angle = 0.95F; ///< how wide you see
    float roofs = 1.4F; ///< how high above the streets your hand is
} pace;

constexpr glm::vec3 nowhere { 9.0F };

struct Visit {
    float now = 0.0F;
    float along = 0.0F; ///< how far along the way
    bool led = true; ///< nobody has scrolled yet
    glm::vec3 eye = way.front().from;
    glm::vec3 sees = way.front().to;
    glm::vec3 points { 0.0F, 1.0F, 0.0F }; ///< which way the pointer points
    glm::vec3 hand = nowhere; ///< over the town, ten houses to one
    glm::vec3 before = nowhere;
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
        along = std::clamp(along, 0.0F, way.size() - 1.001F);
        if (led)
            along += seconds / way[size_t(along)].takes;
        along = std::min(along, way.size() - 1.001F);

        const auto& here = way[size_t(along)];
        const auto& next = way[size_t(along) + 1];
        const float part = along - std::floor(along);
        const float much = Kinesis::damp(0.0F, 1.0F, 1.0F / pace.ease, seconds);
        eye = glm::mix(eye, glm::mix(here.from, next.from, part), much);
        sees = glm::mix(sees, glm::mix(here.to, next.to, part), much);

        reach();
        // To arrive is not a blow.
        const bool arrives = before == nowhere || hand == nowhere;
        speed = arrives ? 0.0F : std::lerp(speed, glm::distance(hand, before) / seconds, 0.5F);
        before = hand;
    }

    [[nodiscard]] Kinesis::ViewTransform view(float aspect) const
    {
        return Kinesis::look_at_perspective(eye, sees, pace.angle, aspect, 0.02F, 100.0F);
    }

    void point_at(double x, double y, const std::shared_ptr<Core::Window>& window)
    {
        const auto& state = window->get_state();
        points = Kinesis::screen_to_ray(
            x, y, state.current_width, state.current_height, view(aspect_ratio(window))).direction;
    }

    /** @brief Follows the pointer down to the roofs. */
    void reach()
    {
        const auto away = Kinesis::ray_plane_parameter(
            { eye, points }, { 0.0F, pace.roofs, 0.0F }, { 0.0F, 1.0F, 0.0F });
        const bool on_it = away && *away < 40.0F;
        const auto there = eye + points * away.value_or(0.0F);
        hand = on_it ? glm::vec3(there.x, 0.0F, there.z) * 0.095F : nowhere;
    }
};
