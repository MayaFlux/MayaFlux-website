#pragma once

#include "syllables.hpp"

#include "MayaFlux/Kinesis/Stochastic/Stochastic.hpp"

/** @brief What somebody can do next. */
enum class Does : uint8_t {
    SAYS, ///< some syllables, as they come
    AGAIN, ///< one syllable, over and over and shorter
    STAYS, ///< on a vowel
    BACKWARDS,
    RESTS,
};

/** @brief One thing somebody does, and when. */
struct Step {
    Does does { Does::RESTS };
    int who {}, syllable {}, many { 1 };
    double at {}, lasts {}; ///< seconds
    double speed { 1.0 };
};

/** @brief How somebody goes about it. */
struct Manner {
    double speed; ///< so that some are larger and some are smaller
    std::array<double, 5> likes; ///< to do each of the things above
    std::array<double, 3> partials; ///< of one low note, which is never sung itself
};

constexpr struct {
    int count { 5 };
    std::array<Manner, 5> all { {
        { 1.00, { 5, 1, 1, 0, 2 }, { 4, 5, 6 } },
        { 0.86, { 2, 0, 4, 0, 3 }, { 3, 4, 5 } },
        { 1.15, { 3, 4, 0, 1, 2 }, { 6, 7, 8 } },
        { 0.93, { 3, 1, 2, 2, 3 }, { 5, 6, 7 } },
        { 1.08, { 4, 2, 1, 1, 4 }, { 7, 8, 9 } },
    } };
} crowd;

/**
 * @brief Somebody on their way through a recording, as a value.
 *
 * It holds where they are and the chance they draw from, and nothing outside of it decides what
 * they do. So a copy that is run ahead does what they will do, and later they do it.
 */
struct Walk {
    const Words* words {};
    int who {}, at {}; ///< the next syllable
    double now {}; ///< seconds since it began
    double rests { 1.0 }; ///< how much more or less they rest
    Kinesis::Stochastic::Stochastic chance; ///< a copy of it goes on as it would have

    Step next()
    {
        const auto& manner = crowd.all[who];
        const int all = std::ssize(words->all);
        auto likes = manner.likes;
        likes.back() *= rests;
        double left = chance.unit() * std::accumulate(likes.begin(), likes.end(), 0.0);
        int which = 0;
        while (which < 4 && left > likes[which]) {
            left -= likes[which++];
        }
        const std::array ways { Does::SAYS, Does::AGAIN, Does::STAYS, Does::BACKWARDS,
            Does::RESTS };
        Step step { .does = ways[which], .who = who, .syllable = at % all, .at = now,
            .speed = manner.speed };
        const auto& own = words->all[at % all];
        const double whole = words->seconds(own.from, own.to) / manner.speed;

        switch (step.does) {
        case Does::SAYS:
            step.many = std::min(1 + std::floor(4.0 * chance.unit()), 1.0 * all - at % all);
            step.lasts = said(at % all, step.many);
            at += step.many;
            break;
        case Does::AGAIN:
            step.many = 2 + std::floor(3.0 * chance.unit());
            step.lasts = whole * (1.0 - std::pow(0.7, step.many)) / 0.3;
            ++at;
            break;
        case Does::STAYS:
            step.lasts = whole + 0.5 + 1.6 * chance.unit();
            ++at;
            break;
        case Does::BACKWARDS:
            step.lasts = whole;
            at += 2;
            break;
        case Does::RESTS:
            step.lasts = 0.25 + 1.3 * chance.unit() * rests;
            at += chance.unit() > 0.7 ? 7 : 0; // and they may have lost their place
            break;
        }
        now += step.lasts;
        return step;
    }

    /** @brief How long it takes them to say some syllables. */
    [[nodiscard]] double said(int first, int many) const
    {
        double seconds = 0.0;
        for (int i = first; i < first + many; ++i) {
            seconds += words->seconds(words->all[i].from, words->all[i].to);
        }
        return seconds / crowd.all[who].speed;
    }
};

/** @brief A way to a word, and by how much it missed before the last breath was fitted. */
struct Way {
    std::vector<Step> steps;
    double misses { 1e9 }; ///< seconds
    uint64_t seed {};
    int lead {}; ///< how many of the words before it they say
    size_t count {}; ///< steps until then
};

/**
 * @brief Finds a way for somebody to be at a word after some seconds.
 *
 * Nothing is sped up or slowed down to get there. Many copies are run ahead, each with other
 * chances. Whoever comes nearest is the one that will happen, and what is missing is a breath.
 */
inline Way find_way(const Walk& from, int word, double seconds, int tries)
{
    Way best;
    const uint64_t first = Walk(from).chance.index(1U << 30U);
    for (int tried = 0; tried < tries; ++tried) {
        Walk ahead = from;
        ahead.now = 0.0;
        ahead.chance.seed(first + tried);
        for (size_t count = 0; ahead.now <= seconds; ++count) {
            for (int lead = 0; lead <= std::min(word, 4); ++lead) {
                const double misses = seconds - ahead.now - ahead.said(word - lead, lead);
                // It is nicer to come to a word through the ones before it.
                if (misses >= 0.0 && misses + 0.02 * (4 - lead) < best.misses) {
                    best = { .misses = misses + 0.02 * (4 - lead), .seed = first + tried,
                        .lead = lead, .count = count };
                }
            }
            ahead.next();
        }
    }

    Walk goes = from; // the same again, and this time it is kept
    goes.now = 0.0;
    goes.chance.seed(best.seed);
    for (size_t i = 0; i < best.count; ++i) {
        best.steps.push_back(goes.next());
    }
    const double says = goes.said(word - best.lead, best.lead);
    best.misses = seconds - goes.now - says;
    if (best.lead > 0) {
        best.steps.push_back({ .does = Does::SAYS, .who = from.who, .syllable = word - best.lead,
            .many = best.lead, .at = seconds - says, .lasts = says,
            .speed = crowd.all[from.who].speed });
    }
    return best;
}
