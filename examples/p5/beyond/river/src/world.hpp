#pragma once

#include "MayaFlux/MayaFlux.hpp"
#include "MayaFlux/SimulationIncludes.hpp"

// Where you are, and where your hand gives water.

constexpr struct {
    uint32_t side = 1152; ///< grains along the ground
    uint32_t crumbs = 12; ///< what each of them is drawn as, near by
    uint32_t bed = 384; ///< cells along it that the river knows
    uint32_t a_second = 30;
} made;

struct World {
    float now = 0.0F;
    std::shared_ptr<Nexus::Locus> you;
    glm::vec3 eye { 0.0F };
    std::array<glm::vec3, 2> ears {};
    glm::vec2 window { 1280.0F, 720.0F };
    float pixels = 720.0F; ///< how many there are from top to bottom, which can be more
    glm::vec3 hand { 0.0F };
    bool gives = false;
    std::vector<glm::vec4> told = std::vector<glm::vec4>(3);

    /** @brief Your hand is where you point, about as high as the land is there. */
    void point(double x, double y)
    {
        auto looks = Kinesis::make_navigation_state({});
        Kinesis::set_viewpoint(looks, you->view()->read());
        const auto view = Kinesis::build_view_transform(looks, window.x / window.y);
        const auto ray = Kinesis::screen_to_ray(x, y, window.x, window.y, view);
        hand = eye + ray.direction * ((0.12F - eye.y) / ray.direction.y);
    }

    void go_on(float seconds)
    {
        now += seconds;
        const auto placed = you->view()->read().first;
        eye = glm::vec3(placed[3]);
        ears = { eye - 0.09F * glm::vec3(placed[0]), eye + 0.09F * glm::vec3(placed[0]) };
        told[0] = { now, seconds, now < 0.1F ? 1.0F : 0.0F, 0.0F };
        told[1] = { hand, gives ? 1.0F : 0.0F };
        told[2] = { eye, pixels };
    }
};
