#pragma once

#include "ragas.hpp"
#include "taalas.hpp"

/** @brief A list of boxes to tick. Any number of them can be ticked, or none. */
struct Choice {
    Portal::Forma::Surface surface;
    std::vector<std::shared_ptr<Portal::Forma::MappedState<bool>>> boxes;
    float left;

    /** @brief One box for everything in the list that has a name and a color. */
    template <typename List>
    Choice(std::shared_ptr<Core::Window> window, std::string title, float left, const List& list)
        : surface(Portal::Forma::create_surface({ .window = window, .name = title }))
        , left(left)
    {
        for (const auto& one : list) {
            const float top = 0.92F - 0.1F * boxes.size();
            const Kinesis::AABB2D box { .min = { left, top - 0.06F },
                .max = { left + 0.06F * 9.0F / 16.0F, top } };
            auto look = Portal::Forma::Geometry::tick_box(
                box, glm::vec3(0.03F), 0.6F * one.color, one.color);
            boxes.push_back(Portal::Forma::create<bool>(surface, std::move(look), false).state);

            auto once = std::make_shared<Portal::Forma::MappedState<float>>();
            Portal::Forma::readout(surface,
                { .min = { left + 0.045F, top - 0.07F }, .max = { left + 0.26F, top + 0.01F } },
                once, [name = one.name](float) { return name; });
            once->write(1.0F);
        }
    }

    bool ticked(size_t which) const { return boxes[which]->value; }

    void tick(size_t which, bool on = true) { boxes[which]->write(on); }

    /** @brief Whether a press belongs to the boxes, and not to the tones. */
    bool covers(glm::vec2 at) const
    {
        return at.x > left - 0.03F && at.x < left + 0.29F && at.y > 0.9F - 0.1F * boxes.size();
    }
};
