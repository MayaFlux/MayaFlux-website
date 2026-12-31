#pragma once

#include "ragas.hpp"

/** @brief A box to tick for each raga. Any number of them can be ticked, or none. */
struct Choice {
    Portal::Forma::Surface surface;
    std::vector<std::shared_ptr<Portal::Forma::MappedState<bool>>> boxes;

    explicit Choice(std::shared_ptr<Core::Window> window)
        : surface(Portal::Forma::create_surface({ .window = window, .name = "ragas" }))
    {
        for (const auto& raga : ragas) {
            const float top = 0.92F - 0.1F * boxes.size();
            const Kinesis::AABB2D box { .min = { -0.97F, top - 0.06F },
                .max = { -0.97F + 0.06F * 9.0F / 16.0F, top } };
            auto look = Portal::Forma::Geometry::tick_box(
                box, glm::vec3(0.03F), 0.6F * raga.color, raga.color);
            boxes.push_back(
                Portal::Forma::create<bool>(surface, std::move(look), boxes.empty()).state);

            auto once = std::make_shared<Portal::Forma::MappedState<float>>();
            Portal::Forma::readout(surface,
                { .min = { -0.925F, top - 0.07F }, .max = { -0.7F, top + 0.01F } }, once,
                [name = raga.name](float) { return name; });
            once->write(1.0F);
        }
    }

    bool ticked(size_t raga) const { return boxes[raga]->value; }

    /** @brief Whether a press belongs to the boxes, and not to the tones. */
    bool covers(glm::vec2 at) const
    {
        return at.x < -0.68F && at.y > 0.9F - 0.1F * boxes.size();
    }
};
