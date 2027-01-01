#pragma once

/** Your side of it: where your hand is, and where you are. */

/** @brief A place to stand, and what to look at from there. */
struct Stand {
    glm::vec3 from;
    glm::vec3 to;
};

/** @brief The way in, through, and out on the far side. The last one leads back to the first. */
const std::vector<Stand> way {
    { { 0.0F, 0.0F, 2.95F }, { 0.0F, 0.0F, 0.0F } },
    { { -1.15F, 0.40F, 1.55F }, { -0.45F, 0.10F, 0.50F } },
    { { -0.62F, 0.15F, 0.92F }, { -0.05F, 0.00F, 0.10F } },
    { { -0.20F, 0.05F, 0.30F }, { 0.50F, -0.10F, -0.50F } },
    { { 0.12F, -0.12F, -0.05F }, { 0.60F, 0.30F, -0.40F } },
    { { 0.28F, -0.02F, -0.28F }, { -0.45F, 0.15F, 0.60F } },
    { { 0.45F, 0.02F, -0.42F }, { -0.45F, 0.12F, 0.60F } },
    { { 1.25F, 0.35F, -1.25F }, { 0.0F, 0.0F, 0.0F } },
    { { 2.10F, 0.45F, 1.70F }, { 0.0F, 0.0F, 0.0F } },
};

/** @brief How the visit goes. */
constexpr struct {
    float meets = 20.0F; ///< seconds outside, before it lets you in
    float leg = 3.4F; ///< seconds from one stand to the next
    float ease = 1.1F; ///< how softly you walk
    float far_angle = 0.72F; ///< how wide you see outside
    float near_angle = 1.25F; ///< and inside
} pace;

/** @brief Goes part of the way from one value to another, as much as fits in this time. */
template <typename T>
T towards(const T& from, const T& to, float speed, float seconds)
{
    return from + (to - from) * (1.0F - std::exp(-speed * seconds));
}

struct Visit {
    float now = 0.0F;
    float along = 0.0F; ///< how far along the way
    bool led = true; ///< nobody has scrolled yet
    glm::vec3 eye = way.front().from;
    glm::vec3 sees = way.front().to;
    glm::vec3 hand { 4.0F, 0.0F, 0.0F };
    glm::vec3 before { 4.0F, 0.0F, 0.0F };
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
        speed = std::lerp(speed, glm::distance(hand, before) / seconds, 0.5F);
        before = hand;
        if (led && now > pace.meets)
            along += seconds / pace.leg;

        const float stands = way.size();
        const float at = along - stands * std::floor(along / stands);
        const auto& here = way[size_t(at)];
        const auto& next = way[(size_t(at) + 1) % way.size()];
        const float part = at - std::floor(at);
        eye = towards(eye, glm::mix(here.from, next.from, part), pace.ease, seconds);
        sees = towards(sees, glm::mix(here.to, next.to, part), pace.ease, seconds);
    }

    [[nodiscard]] float angle() const
    {
        return glm::mix(pace.near_angle, pace.far_angle, glm::smoothstep(0.8F, 2.0F, glm::length(eye)));
    }

    /** @brief Which way you look, and how wide you see. */
    [[nodiscard]] glm::vec4 ahead() const
    {
        return { glm::normalize(sees - eye), std::tan(angle() * 0.5F) };
    }

    [[nodiscard]] Kinesis::ViewTransform view(const std::shared_ptr<Core::Window>& window) const
    {
        return Kinesis::look_at_perspective(eye, sees, angle(), aspect_ratio(window), 0.02F, 20.0F);
    }

    /** @brief Puts the hand on what the pointer is over: the near side from outside, the wall from inside. */
    void reach(double x, double y, const std::shared_ptr<Core::Window>& window)
    {
        const auto& state = window->get_state();
        const auto ray = Kinesis::screen_to_ray(x, y, state.current_width, state.current_height, view(window));
        const float middle = -glm::dot(ray.origin, ray.direction);
        const float miss = glm::length(ray.origin + ray.direction * middle);
        const float half = std::sqrt(std::max(0.95F * 0.95F - miss * miss, 0.0F));
        const bool inside = glm::length(ray.origin) < 0.95F;
        hand = ray.origin + ray.direction * (inside ? middle + half : middle - half);
    }
};
