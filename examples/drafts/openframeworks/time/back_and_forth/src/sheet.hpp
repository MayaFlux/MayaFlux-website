#pragma once

#include "MayaFlux/MayaFlux.hpp"

using namespace MayaFlux;

/** @brief A stretch of cloth, a little larger than the picture. The shader has the first four. */
constexpr struct {
    int across { 65 };
    int up { 37 };
    float width { 2.0F }; ///< from the middle to the side
    float height { 1.12F };
    float step { 1.0F / 60.0F }; ///< seconds
    float passes_on { 0.75F }; ///< how fast a fold travels
    float calm { 0.9F }; ///< how soon it lies still
    float most { 0.75F }; ///< how far any of it can be moved
} linen;

/**
 * @brief The picture, as something that can be folded.
 *
 * Any part of it can be pushed. It takes the parts beside it along, and those take others, so a
 * fold arrives somewhere else later. The voices push it, and they are where it takes them.
 */
struct Sheet {
    /** @brief What it is like at some place. */
    struct Fold {
        glm::vec2 moved {};
        float opens {}; ///< above zero it is drawn apart here, below zero it is pushed together
        float turns {}; ///< against the clock above zero
    };

    std::array<glm::vec2, linen.across * linen.up> moved {}, goes {};
    float home { 0.6F }; ///< how strongly it wants to lie flat

    /** @brief Pushes at everything near a place. The push is asked for by the way from there. */
    template <typename Push>
    void push(glm::vec2 where, float reach, Push&& way)
    {
        for (int row = 1; row + 1 < linen.up; ++row) {
            for (int column = 1; column + 1 < linen.across; ++column) {
                const glm::vec2 from = place(column, row) + moved[index(column, row)] - where;
                const float near = glm::dot(from, from) / (reach * reach);
                if (near < 6.0F) {
                    goes[index(column, row)] += linen.step * std::exp(-near) * way(from / reach);
                }
            }
        }
    }

    void move()
    {
        const glm::vec2 cell { 2.0F * linen.width / (linen.across - 1),
            2.0F * linen.height / (linen.up - 1) };
        const glm::vec2 passes = linen.passes_on * linen.passes_on / (cell * cell);
        const float calms = std::exp(-linen.calm * linen.step);
        for (int row = 1; row + 1 < linen.up; ++row) {
            for (int column = 1; column + 1 < linen.across; ++column) {
                const int i = index(column, row);
                const auto beside = moved[i - 1] + moved[i + 1] - 2.0F * moved[i];
                const auto over = moved[i - linen.across] + moved[i + linen.across]
                    - 2.0F * moved[i];
                const float far = glm::length(moved[i]) / linen.most;
                const float back = home + 30.0F * far * far * far * far;
                goes[i] += linen.step * (passes.x * beside + passes.y * over - back * moved[i]);
                goes[i] *= calms;
            }
        }
        for (size_t i = 0; i < moved.size(); ++i) {
            moved[i] += linen.step * goes[i];
        }
    }

    [[nodiscard]] Fold at(glm::vec2 where) const
    {
        const float x = std::clamp((where.x / linen.width + 1.0F) * 0.5F * (linen.across - 1), 1.0F,
            linen.across - 3.01F);
        const float y = std::clamp((where.y / linen.height + 1.0F) * 0.5F * (linen.up - 1), 1.0F,
            linen.up - 3.01F);
        const int column = x, row = y;
        const auto beside = [&](int i) { return glm::mix(moved[i], moved[i + 1], x - column); };
        const auto between = [&](int side, int above) {
            const int i = index(column + side, row + above);
            return glm::mix(beside(i), beside(i + linen.across), y - row);
        };
        const float columns = 0.25F * (linen.across - 1) / linen.width; // in twice their distance
        const float rows = 0.25F * (linen.up - 1) / linen.height;
        const auto wide = (between(1, 0) - between(-1, 0)) * columns;
        const auto high = (between(0, 1) - between(0, -1)) * rows;
        return { .moved = between(0, 0), .opens = wide.x + high.y, .turns = wide.y - high.x };
    }

private:
    [[nodiscard]] int index(int column, int row) const { return row * linen.across + column; }
    [[nodiscard]] glm::vec2 place(int column, int row) const
    {
        return { linen.width * (2.0F * column / (linen.across - 1) - 1.0F),
            linen.height * (2.0F * row / (linen.up - 1) - 1.0F) };
    }
};
