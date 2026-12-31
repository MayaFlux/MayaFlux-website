#pragma once

#include "ground.hpp"

#include "MayaFlux/Transitive/Memory/SnapshotCell.hpp"

/**
 * @brief Something you said in one breath, and where in the round it is said.
 *
 * It keeps the shape you drew, slides and all. Only its pitch leans to the tones.
 */
struct Phrase {
    struct Point {
        double when; ///< Matras since it began
        Between where;
    };

    /** @brief A tone it comes to and stays on a little. This is where a string is plucked. */
    struct Stop {
        double when;
        size_t tone;
    };

    double start = 0.0; ///< Matras since sam
    std::vector<Point> points;
    std::vector<Stop> stops;
    int name = 0;
    int family = 0; ///< An offshoot has the family of what it grew from, and goes where that goes
    double fork = 0.0; ///< Matras it has in common with it
    int times = 1; ///< How often it is said, one after the other. The last one is where you put it
    double apart = 0.0; ///< Matras from one time to the next

    double lasts() const { return points.empty() ? 0.0 : points.back().when; }

    double pitch(double when, const Ground& ground) const
    {
        const auto next = std::ranges::lower_bound(points, when, {}, &Point::when);
        if (next == points.begin() || next == points.end()) {
            const auto& last = next == points.end() ? points.back() : points.front();
            return ground.sounding(last.where);
        }
        const auto& a = *std::prev(next);
        const double part = (when - a.when) / std::max(1e-6, next->when - a.when);
        return std::lerp(ground.sounding(a.where), ground.sounding(next->where), part);
    }

    /** @brief The same as far as here, and then nothing yet. */
    Phrase branch(double here) const
    {
        Phrase grown = *this;
        grown.fork = here;
        std::erase_if(grown.points, [here](auto& one) { return one.when > here; });
        std::erase_if(grown.stops, [here](auto& one) { return one.when > here - 0.05; });
        return grown;
    }

    /** @brief Where a string is plucked, in everything drawn since a time. */
    void find_stops(double since)
    {
        for (size_t i = 0; i < points.size(); ++i) {
            const size_t tone = points[i].where.nearest();
            size_t end = i;
            while (end + 1 < points.size() && points[end + 1].where.nearest() == tone) {
                ++end;
            }
            const bool stays = points[end].when - points[i].when > 0.2 || i == 0;
            const bool another = stops.empty() || stops.back().tone != tone;
            if (points[i].when >= since && stays && another) {
                stops.push_back({ points[i].when, tone });
            }
            i = end;
        }
    }

    /** @brief A tone struck at a time, and held until just before the next. */
    void strike(double when, size_t tone)
    {
        const double slide = 0.22;
        if (!points.empty() && when - slide > lasts()) {
            points.push_back({ when - slide, points.back().where });
        }
        points.push_back({ when, { tone, tone, 0.0 } });
        stops.push_back({ when, tone });
    }
};

using Kept = std::shared_ptr<const Phrase>;

/** @brief One time that a phrase is said. */
struct Saying {
    Kept phrase;
    double start = 0.0; ///< Matras since sam
    double lasts = 0.0;
};

/** @brief Every phrase you have kept. The picture changes them while the sitar reads them. */
struct Phrases {
    Memory::SnapshotCell<std::vector<Kept>> all { std::vector<Kept> {} };

    std::vector<Kept> now() const { return *all.read(); }

    void keep(const Phrase& phrase)
    {
        all.update([&](auto& kept) { kept.push_back(std::make_shared<const Phrase>(phrase)); });
    }

    void clear() { all.publish({}); }

    /** @brief Do something to a whole family at once. */
    template <typename Change>
    void change(int family, Change change)
    {
        all.update([&](auto& kept) {
            for (auto& one : kept) {
                if (one->family == family) {
                    Phrase changed = *one;
                    change(changed);
                    one = std::make_shared<const Phrase>(changed);
                }
            }
        });
    }

    /** @brief Without this one. What grew from it stays, and has all of itself. */
    void let_go(const Phrase& gone)
    {
        all.update([&](auto& kept) {
            std::erase_if(kept, [&](const Kept& one) { return one->name == gone.name; });
        });
        change(gone.family, [](Phrase& one) { one.fork = 0.0; });
    }

    /** @brief Every time that anything is said in one round, as far as there is room for it. */
    std::vector<Saying> sayings() const
    {
        std::vector<Saying> found;
        for (const auto& one : now()) {
            found.push_back({ one, one->start, one->lasts() });
            for (int back = 1; back < one->times; ++back) {
                const double start = one->start - back * one->apart;
                if (start >= -0.01) {
                    found.push_back({ one, std::max(0.0, start),
                        std::min(one->lasts(), one->apart - 0.1) });
                }
            }
        }
        return found;
    }

    /**
     * @brief The next to be said. Of those that lie over each other, any but the last one said.
     * @return Without a phrase, when there are none
     */
    Saying next(const Round& round, int last) const
    {
        const auto said = sayings();
        const auto far = [&](const Saying& one) { return round.until(one.start); };
        const auto first = std::ranges::min_element(said, {}, far);
        if (first == said.end()) {
            return {};
        }
        std::vector<Saying> could;
        for (const auto& one : said) {
            if (far(one) < far(*first) + first->lasts) {
                could.push_back(one);
            }
        }
        const auto again = [last](const Saying& one) { return one.phrase->name == last; };
        if (!std::ranges::all_of(could, again)) {
            std::erase_if(could, again);
        }
        return could[get_uniform_random(0.0, could.size() - 0.001)];
    }
};
