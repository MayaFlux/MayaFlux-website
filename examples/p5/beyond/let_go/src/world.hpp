#pragma once

#include "MayaFlux/MayaFlux.hpp"
#include "MayaFlux/SimulationIncludes.hpp"
#include "MayaFlux/Kriya/ReflowHelpers/ReflowLive.hpp"

// Four bodies, the threads between them, and you.

/** @brief How large everything is, and how late memory is. */
constexpr struct {
    uint32_t side = 768; ///< grains along the ground
    glm::uvec3 air { 96, 48, 96 }; ///< cells of air over it, and one seed for each
    size_t floor = 96UL * 96UL; ///< cells of air that lie on the ground
    size_t lands = 384UL * 384UL; ///< places where a seed can land
    uint32_t a_second = 30;
    size_t threads = 3; ///< how many can be tied at once
    double behind = 26.0; ///< how many seconds late memory gives back
} made;

enum Body { Land, Air, Swarm, Past };

/** @brief The second body feels what the first one does. */
struct Thread {
    int from;
    int to;
    bool operator==(const Thread&) const = default;
};

/** @brief What is tied, where you are, where your hand is, and how the ground is doing. */
struct World {
    float now = 0.0F;
    float alone = 0.0F; ///< seconds since you last touched anything
    float alive = 0.0F; ///< how much of the ground is, from 0 to 1
    std::vector<Thread> tied;
    std::vector<float> remembered = std::vector<float>(made.floor);
    std::vector<glm::vec4> told = std::vector<glm::vec4>(9);

    std::shared_ptr<Nexus::Locus> you;
    glm::vec3 eye { 0.0F };
    std::array<glm::vec3, 2> ears {};
    glm::vec2 window { 1280.0F, 720.0F };
    float pixels = 720.0F; ///< how many there are from top to bottom, which can be more
    glm::vec2 pointer { 0.0F }; ///< up is up, and 1 is half the height of the window
    glm::vec3 hand { 0.0F };
    bool gives = false; ///< your hand is on the ground
    std::function<void()> ask; ///< asks the ground how it is
    uint32_t pictures = 0;
    int from = -1; ///< the mark a thread is being drawn from

    /** @brief Ties a thread, or unties it. One too many takes the oldest away. */
    void tie(Thread thread)
    {
        alone = 0.0F;
        if (std::erase(tied, thread))
            return;
        tied.push_back(thread);
        if (tied.size() > made.threads)
            tied.erase(tied.begin());
    }

    /** @brief The body whose mark lies under the pointer, or -1. */
    [[nodiscard]] int mark() const
    {
        const glm::vec2 middle { 0.36F - window.x / window.y, -0.62F };
        const std::array<glm::vec2, 4> marks { { { -1, -1 }, { -1, 1 }, { 1, 1 }, { 1, -1 } } };
        for (int body = Land; body <= Past; ++body)
            if (glm::distance(pointer, middle + 0.136F * marks[body]) < 0.08F)
                return body;
        return -1;
    }

    [[nodiscard]] Kinesis::ViewTransform view() const
    {
        auto looks = Kinesis::make_navigation_state({});
        Kinesis::set_viewpoint(looks, you->view()->read());
        return Kinesis::build_view_transform(looks, window.x / window.y);
    }

    void point(double x, double y)
    {
        pointer = (glm::vec2(x, window.y - y) * 2.0F - window) / window.y;
        const auto ray = Kinesis::screen_to_ray(x, y, window.x, window.y, view());
        hand = eye + ray.direction * ((0.06F - eye.y) / ray.direction.y);
    }

    /** @brief On a mark your hand takes up a thread. Anywhere else it gives the ground life. */
    void press()
    {
        from = mark();
        gives = from < 0;
    }

    void release()
    {
        const int to = mark();
        if (from >= 0 && to >= 0 && from != to)
            tie({ from, to });
        from = -1;
        gives = false;
    }

    void go_on(float seconds)
    {
        now += seconds;
        if (++pictures % 8 == 0 && ask)
            ask();
        alone = gives ? 0.0F : alone + seconds;
        const auto placed = you->view()->read().first;
        const glm::vec3 stands { placed[3] };
        ears = { stands - 0.09F * glm::vec3(placed[0]), stands + 0.09F * glm::vec3(placed[0]) };
        const auto moves = now > 0.2F ? (stands - eye) / seconds : glm::vec3(0.0F);
        eye = stands;

        told[0] = { now, seconds, now < 0.1F ? 1.0F : 0.0F, alone };
        told[1] = { hand.x, alive, hand.z, gives ? 1.0F : 0.0F };
        std::fill(told.begin() + 2, told.begin() + 6, glm::vec4(0.0F));
        for (const auto& thread : tied)
            told[2 + thread.from][thread.to] = 1.0F;
        told[6] = { window.x / window.y, from, pointer };
        told[7] = glm::vec4(eye, pixels);
        told[8] = glm::vec4(moves, 0.0F);
    }
};
