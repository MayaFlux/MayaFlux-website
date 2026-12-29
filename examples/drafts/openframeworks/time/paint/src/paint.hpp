#pragma once

#include "throat.hpp"

/** @brief Somebody who reads along a brushstroke of their own. */
struct Voice {
    std::array<glm::vec2, 4> home; ///< the four points their line is drawn by
    double speed; ///< so that some are larger and some are smaller
    int begins; ///< the phrase they begin with
    std::array<double, 3> partials; ///< of one low note, which is never sung itself
};

/** @brief The painting before anybody has touched it. The shader has the first three as well. */
constexpr struct {
    int voices { 5 };
    int words { 11 }; ///< syllables in the line of each
    int points { 10 }; ///< in the stroke of one syllable
    std::array<Voice, 5> all { {
        { { { { -1.55F, 0.10F }, { -1.25F, 1.05F }, { -0.55F, 0.85F }, { -0.62F, 0.22F } } }, 1.0,
            1, { 4, 5, 6 } },
        { { { { -0.20F, 0.78F }, { 0.55F, 0.35F }, { 0.75F, 1.10F }, { 1.52F, 0.70F } } }, 0.87, 3,
            { 3, 4, 5 } },
        { { { { -1.42F, -0.72F }, { -0.95F, -0.05F }, { -0.45F, -1.15F }, { 0.10F, -0.62F } } },
            1.12, 8, { 6, 7, 8 } },
        { { { { 1.50F, 0.28F }, { 0.95F, 0.05F }, { 1.65F, -0.55F }, { 0.92F, -0.80F } } }, 0.94,
            12, { 5, 6, 7 } },
        { { { { -0.18F, 0.16F }, { 0.20F, -0.42F }, { 0.45F, 0.40F }, { 0.66F, -0.34F } } }, 0.8,
            16, { 3, 4, 9 } },
    } };
    double low { 54.0 }; ///< about how low the note is that everybody is tuned to
} painting;

/** @brief What happens under the brush. */
constexpr struct {
    float each { 0.27F }; ///< how far the hand goes for one syllable
    float reach { 0.14F }; ///< from how far it takes up paint
    float slow { 0.135F }; ///< how wide a slow stroke is
    float quick { 0.050F };
    float smears { 0.55F }; ///< how much it takes along of what it goes over
    int lasts { 9 }; ///< how often a syllable is said where it was painted, until it is worn off
    float dries { 0.7F }; ///< seconds in which it goes home then
} brush;

/** @brief One syllable as paint. */
struct Dab {
    std::array<glm::vec2, painting.points> path {}, home {};
    float width {};
    int order {}; ///< what was painted later lies over it
    bool painted {};
};

/** @brief What whoever says it has to know of it. */
struct Said {
    std::atomic<double> lasts {}, height {}, rises {}; ///< seconds, how high it is held, octaves
    std::atomic<double> from_x {}, from_y {}, to_x {}, to_y {};
    std::atomic<int> times {}; ///< it was said since it was painted
    std::atomic<bool> painted {};
};

/** @brief A point on a curve that is drawn by four. */
inline glm::vec2 along(const std::array<glm::vec2, 4>& by, float t)
{
    const auto a = glm::mix(by[0], by[1], t), b = glm::mix(by[1], by[2], t);
    const auto c = glm::mix(by[2], by[3], t);
    return glm::mix(glm::mix(a, b, t), glm::mix(b, c, t), t);
}

/** @brief The same curve in as many points as a dab has. */
inline auto evenly(std::span<const glm::vec2> path)
{
    std::array<glm::vec2, painting.points> even {};
    for (int i = 0; i < painting.points; ++i) {
        const float at = 1.0F * i * (path.size() - 1) / (painting.points - 1);
        const size_t before = at;
        even[i] = glm::mix(path[before], path[std::min(before + 1, path.size() - 1)], at - before);
    }
    return even;
}

/** @brief All of the paint, and the words in it. */
struct Painting {
    using Line = std::array<Dab, painting.words>;

    const Words* words {};
    std::array<Line, painting.voices> lines;
    std::array<std::array<Said, painting.words>, painting.voices> said;
    double low { 54.0 };
    int orders {};

    /** @brief Which syllable of the recording it is. */
    [[nodiscard]] const Syllable& word(int who, int at) const
    {
        const int phrases = std::ssize(words->phrases), all = std::ssize(words->all);
        return words->all[(words->phrases[painting.all[who].begins % phrases].first + at) % all];
    }

    void takes(const Words& recording)
    {
        words = &recording;
        const double spoken = words->all.front().pitch;
        low = spoken / std::max(std::round(spoken / painting.low), 1.0);
        for (int who = 0; who < painting.voices; ++who) {
            for (int at = 0; at < painting.words; ++at) {
                auto& dab = lines[who][at];
                for (int i = 0; i < painting.points; ++i) {
                    const float t = (at + 1.0F * i / (painting.points - 1)) / painting.words;
                    dab.home[i] = ::along(painting.all[who].home, t);
                }
                dab.path = dab.home;
                dab.order = who;
                goes_home(who, at);
            }
        }
        orders = painting.voices;
    }

    /** @brief It is said again as it was spoken, and its paint will find its way back. */
    void goes_home(int who, int at)
    {
        const auto& own = word(who, at);
        auto& dab = lines[who][at];
        const double seconds = words->seconds(own.from, own.to) / painting.all[who].speed;
        dab.painted = false;
        dab.width = Kinesis::map_clamped(seconds, 0.12, 0.7, 0.045, 0.100);
        tell(who, at, seconds, 0.0);
    }

    /** @brief A syllable is where the hand has put it, for as long as the hand took. */
    void paint(int who, int at, std::span<const glm::vec2> path, double seconds)
    {
        auto& dab = lines[who][at];
        const float quick = glm::distance(path.front(), path.back()) / std::max(seconds, 0.02);
        dab.path = evenly(path);
        dab.width = Kinesis::map_clamped(quick, 0.15F, 2.2F, brush.slow, brush.quick);
        dab.painted = true;
        const auto& partials = painting.all[who].partials;
        tell(who, at, seconds, low * partials[at % partials.size()]);
    }

    /** @brief The brush goes over others and takes them along, and they come into its key. */
    void smear(int who, glm::vec2 at, glm::vec2 moved, double height)
    {
        for (int other = 0; other < painting.voices; ++other) {
            for (int i = 0; other != who && i < painting.words; ++i) {
                auto& dab = lines[other][i];
                float most = 0.0F;
                for (auto& point : dab.path) {
                    const auto from = point - at;
                    const float near
                        = std::exp(-glm::dot(from, from) / (brush.reach * brush.reach));
                    point += brush.smears * near * moved;
                    most = std::max(most, near);
                }
                if (most > 0.35F) {
                    dab.painted = true;
                    const auto& own = word(other, i);
                    const double spoken = words->seconds(own.from, own.to);
                    const double longer = glm::distance(dab.path.front(), dab.path.back());
                    const double octaves = std::round(std::log2(own.pitch / height));
                    tell(other, i, spoken + 2.5 * longer, height * std::exp2(octaves));
                }
            }
        }
    }

    /** @brief What was said often enough is worn off, and its paint slides back. */
    void dries(float step)
    {
        for (int who = 0; who < painting.voices; ++who) {
            for (int at = 0; at < painting.words; ++at) {
                auto& dab = lines[who][at];
                if (dab.painted && said[who][at].times >= brush.lasts) {
                    goes_home(who, at);
                }
                if (!dab.painted) {
                    for (int i = 0; i < painting.points; ++i) {
                        dab.path[i].x
                            = Kinesis::damp(dab.path[i].x, dab.home[i].x, brush.dries, step);
                        dab.path[i].y
                            = Kinesis::damp(dab.path[i].y, dab.home[i].y, brush.dries, step);
                    }
                }
            }
        }
    }

private:
    void tell(int who, int at, double seconds, double height)
    {
        const auto& path = lines[who][at].path;
        auto& of = said[who][at];
        of.lasts = seconds;
        of.height = height;
        of.rises = std::clamp(0.9 * (path.back().y - path.front().y), -0.5, 0.5);
        of.from_x = path.front().x;
        of.from_y = path.front().y;
        of.to_x = path.back().x;
        of.to_y = path.back().y;
        of.times = 0;
        of.painted = height > 0.0;
    }
};
