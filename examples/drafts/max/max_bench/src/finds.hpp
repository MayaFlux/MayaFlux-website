#pragma once

#include "MayaFlux/Kinesis/Geometry2D.hpp"
#include "MayaFlux/Kinesis/PathShape.hpp"
#include "MayaFlux/WorkflowIncludes.hpp"

#include "film.hpp"

using Sound = std::shared_ptr<Yantra::Common::AudioSource>;
using Span = std::pair<uint64_t, uint64_t>;

/** What counts as a find, and what a machine takes for one. */
constexpr struct {
    size_t points = 48;
    float least = 0.04F; ///< A ring smaller than this share of the picture is a slip
    double shortest = 0.35; ///< Seconds
    double bridge = 0.3; ///< Movement that pauses for less goes on
    double busy = 0.7; ///< This share of the film moves less than what is found
} find;

/** Where in the picture a find is, from 0 to 1 across and down. It is kept on the find itself. */
struct Outline {
    std::vector<glm::vec2> ring;
    std::vector<std::array<uint32_t, 3>> triangles;
};

/** Its place in the row. Kept on the find too. */
struct Rank {
    double value {};
};

/** One find: a region of one of the sound's lists. */
struct Find {
    std::shared_ptr<Kakshya::RegionGroup> list;
    size_t index {};

    [[nodiscard]] Kakshya::Region& region() const { return list->regions[index]; }
    [[nodiscard]] Span span() const
    {
        return { region().start_coordinates[0], region().end_coordinates[0] + 1 };
    }
    [[nodiscard]] double rank() const
    {
        const auto* rank = region().get<Rank>();
        return rank ? rank->value : 1.0e9 + span().first;
    }
    bool operator==(const Find& other) const
    {
        return list == other.list && index == other.index;
    }
};

/** What a find covers when nobody has drawn on the picture. */
inline const Outline whole_picture { .ring = { { 0, 0 }, { 1, 0 }, { 1, 1 }, { 0, 1 } },
    .triangles = { { 0, 1, 2 }, { 0, 2, 3 } } };

inline const Outline& outline_of(const Kakshya::Region& region)
{
    const auto* drawn = region.get<Outline>();
    return drawn ? *drawn : whole_picture;
}

/** @brief Everything found in a sound, whoever found it, as it lies in the row. */
inline std::vector<Find> finds_in(const Sound& sound)
{
    std::vector<Find> out;
    for (const auto& list : sound->groups) {
        for (size_t i = 0; list != sound->queued && i < list->regions.size(); ++i) {
            if (!list->regions[i].start_coordinates.empty()) {
                out.push_back({ list, i });
            }
        }
    }
    std::ranges::stable_sort(out, {}, &Find::rank);
    return out;
}

/** @brief Give each find its place, in the order they are in. */
inline void settle(const std::vector<Find>& row)
{
    for (size_t i = 0; i < row.size(); ++i) {
        row[i].region().set(Rank { 1.0 * i });
    }
}

/** @brief The ring a drawn line makes, or nothing when it encloses too little. */
inline std::optional<Outline> ring_of(std::vector<glm::vec2> path)
{
    if (path.size() < 4) {
        return std::nullopt;
    }
    glm::vec2 low = path.front();
    glm::vec2 high = path.front();
    for (const glm::vec2 point : path) {
        low = glm::min(low, point);
        high = glm::max(high, point);
    }
    if (high.x - low.x < find.least || high.y - low.y < find.least) {
        return std::nullopt;
    }

    path.push_back(path.front());
    Outline out { .ring = Kinesis::resample_uniform(path, find.points + 1), .triangles = {} };
    out.ring.pop_back();
    out.triangles = Kinesis::triangulate_polygon(out.ring);
    if (out.triangles.empty()) {
        return std::nullopt;
    }
    return out;
}

/** @brief The stretches where the picture moves more than it mostly does, in frames of the sound. */
inline std::vector<Span> where_it_moves(const Film& film, double sound_rate)
{
    if (film.held() < 8) {
        return {};
    }
    auto sorted = film.movement;
    std::ranges::sort(sorted);
    const double bar = sorted[sorted.size() * find.busy];
    const double to_sound = sound_rate / film.rate();

    std::vector<Span> out;
    for (uint32_t i = 0; i < film.held(); ++i) {
        if (film.movement[i] <= bar) {
            continue;
        }
        const uint64_t from = i * to_sound;
        const uint64_t to = (i + 1) * to_sound;
        if (!out.empty() && from - out.back().second < find.bridge * sound_rate) {
            out.back().second = to;
        } else {
            out.emplace_back(from, to);
        }
    }
    std::erase_if(out, [&](const Span& one) {
        return one.second - one.first < find.shortest * sound_rate;
    });
    return out;
}
