#pragma once

#include "throat.hpp"
#include "walk.hpp"

/** @brief How they meet. Times are in seconds. */
constexpr struct {
    int tries { 240 }; ///< futures of each voice that are looked at
    double low { 54.0 }; ///< about how low the note is that everybody is tuned to
    std::array<double, 6> moves { 1.0, 8.0 / 9.0, 4.0 / 5.0, 1.0, 6.0 / 5.0, 7.0 / 8.0 };
    double chord { 1.0 }; ///< that the word lasts on which they meet
    double word { 0.42 }; ///< and each one after it, which they say together
    double last { 2.2 };
    double misses { 0.55 }; ///< by how much somebody can be late
    int samples { 64 }; ///< of the path of a voice, for the picture
    float wide { 0.24F }; ///< how far a path can go astray
} meeting;

/** @brief What is asked for: where, how long until then, and what comes of it. */
struct Asked {
    glm::vec2 where {};
    double seconds { 6.0 };
    int phrase {};
    int voices { 5 };
    double rests { 1.0 }; ///< how much they rest on the way
    int says { 7 }; ///< words they say together from there, at most
    double stays { 1.0 }; ///< how much longer or shorter they stay there
    int late { -1 }; ///< somebody who will not make it, or nobody
};

/** @brief One thing for a throat to do, at a time. */
struct Cue {
    double at {};
    int who {};
    Throat::Piece piece;
    const Syllable* holds {}; ///< a vowel to stay on instead
    double height {}, slides { 0.2 };
    bool waits {}; ///< for the hand to let go
};

/** @brief The way of all of them from one meeting to the next, before anybody has gone it. */
struct Leg {
    using Path = std::array<glm::vec4, meeting.samples>; ///< aside, above, how thick, unused

    Asked asked;
    glm::vec2 from {};
    float bend {};
    float reached { 1.0F }; ///< how much of it was gone, if they were asked to go elsewhere
    int number {}; ///< no two have the same
    double ends {}; ///< seconds, with what they say together
    std::vector<Cue> cues;
    std::array<Path, crowd.count> paths {};
    std::array<Path, 2 * crowd.count> others {}; ///< some that were looked at and not taken
    std::array<double, crowd.count> misses {};

    /** @brief Where a voice is on its way, which is where it is heard. */
    [[nodiscard]] glm::vec2 place(int who, double seconds) const
    {
        const float along = std::clamp(seconds / asked.seconds, 0.0, 1.0);
        const auto way = asked.where - from;
        const float far = std::max(glm::length(way), 1e-3F);
        const glm::vec2 beside { -way.y / far, way.x / far };
        const int sample = along * (meeting.samples - 1);
        const float aside = paths[who][sample].x + 4.0F * bend * along * (1.0F - along);
        return from + way * along + beside * aside;
    }
};

/** @brief What a throat has to do for one step of a walk. */
inline void add_cues(std::vector<Cue>& cues, const Words& words, const Step& step, double height)
{
    const auto& own = words.all[step.syllable];
    const double speed = step.speed;
    double at = step.at;
    const auto say = [&](Throat::Piece piece, double lasts) {
        piece.speed = speed;
        cues.push_back({ .at = at, .who = step.who, .piece = piece });
        at += lasts;
    };
    switch (step.does) {
    case Does::SAYS:
        for (int i = step.syllable; i < step.syllable + step.many; ++i) {
            const auto& next = words.all[i];
            say({ .from = next.from, .to = next.to }, words.seconds(next.from, next.to) / speed);
        }
        break;
    case Does::AGAIN:
        for (int time = 0; time < step.many; ++time) {
            const double part = std::pow(0.7, time);
            const double lasts = words.seconds(own.from, own.to) * part;
            say({ .from = own.from, .to = own.from + words.samples(lasts) }, lasts / speed);
        }
        break;
    case Does::STAYS: {
        const size_t into = own.opens + words.samples(0.025);
        say({ .from = own.from, .to = into }, words.seconds(own.from, own.opens) / speed);
        cues.push_back({ .at = at, .who = step.who, .holds = &own, .height = height });
        at = step.at + step.lasts - words.seconds(own.closes, own.to) / speed;
        say({ .from = own.closes - words.samples(0.02), .to = own.to }, 0.0);
        break;
    }
    case Does::BACKWARDS:
        say({ .from = own.from, .to = own.to, .backwards = true }, 0.0);
        break;
    case Does::RESTS:
        cues.push_back({ .at = at, .who = step.who });
        break;
    }
}

/** @brief How a way looks. It winds as far as somebody talks, and is as thick as they are loud. */
inline Leg::Path path_of(std::span<const Step> steps, double seconds, int who)
{
    Leg::Path path {};
    const double each = seconds / (meeting.samples - 1);
    const double round = who % 2 == 0 ? 1.0 : -1.0;
    double turned = 1.3 * who;
    size_t is = 0;
    for (int i = 0; i < meeting.samples; ++i) {
        const double now = i * each;
        while (is + 1 < steps.size() && steps[is + 1].at <= now) {
            ++is;
        }
        const auto& step = steps[std::min(is, steps.size() - 1)];
        const double within = step.lasts > 0.0 ? (now - step.at) / step.lasts : 0.0;
        double thick = 0.25, turns = 0.7;
        if (step.does == Does::SAYS) {
            thick = 0.72 + 0.28 * std::cos(2.0 * std::numbers::pi * within * step.many);
            turns = 2.6;
        } else if (step.does == Does::AGAIN) {
            thick = 0.8 - 0.4 * within;
            turns = 7.0 * std::cos(2.0 * std::numbers::pi * within * step.many);
        } else if (step.does == Does::STAYS) {
            thick = 1.25;
            turns = 0.25;
        } else if (step.does == Does::BACKWARDS) {
            thick = 0.65;
            turns = -4.0;
        }
        turned += round * turns * std::min(each, 0.4);
        const double along = 1.0 * i / (meeting.samples - 1);
        const double far = meeting.wide * std::pow(std::sin(std::numbers::pi * along), 0.8)
            * std::min(0.35 + seconds / 9.0, 1.0) * (0.55 + 0.13 * who);
        const double aside = far * std::sin(turned), above = far * std::cos(turned);
        path[i] = { aside, above, thick, 0.0 };
    }
    for (int pass = 0; pass < 5; ++pass) { // nobody turns a corner at once
        for (int i = 1; i + 1 < meeting.samples; ++i) {
            path[i] = 0.25F * path[i - 1] + 0.5F * path[i] + 0.25F * path[i + 1];
        }
    }
    return path;
}

/**
 * @brief Runs all of them ahead and writes down how they will come to a word together.
 *
 * The walks are left where they will be afterwards.
 */
inline Leg plan(
    std::array<Walk, crowd.count>& walks, glm::vec2 from, const Asked& asked, int number)
{
    const Words& words = *walks.front().words;
    const auto [first, last] = words.phrases[asked.phrase % words.phrases.size()];
    const int together = std::min(last - first, asked.says - 1);
    const auto& word = words.all[first];
    const size_t head = words.head(word, 0.14);
    const double before = words.seconds(head, word.opens); // the vowel is what they meet on
    const double spoken = words.all.front().pitch;
    const double low = spoken / std::max(std::round(spoken / meeting.low), 1.0)
        * meeting.moves[number % meeting.moves.size()];

    Leg leg { .asked = asked, .from = from, .number = number };
    leg.bend = 0.22F * std::sin(2.4F * number) * std::min(glm::distance(from, asked.where), 1.0F);
    const double arrive = std::max(asked.seconds - before, 0.05);
    for (int who = 0; who < crowd.count; ++who) {
        auto& walk = walks[who];
        const auto& partials = crowd.all[who].partials;
        const auto note = [&](int which) { return low * partials[which % partials.size()]; };
        if (who >= asked.voices) {
            const Step rests { .who = who };
            leg.paths[who] = path_of({ &rests, 1 }, asked.seconds, who);
            for (auto& sample : leg.paths[who]) {
                sample.z = 0.0F;
            }
            continue;
        }
        walk.rests = asked.rests;
        const auto way = find_way(walk, first, arrive, meeting.tries);
        leg.misses[who] = way.misses;
        for (const auto& step : way.steps) {
            add_cues(leg.cues, words, step, note(step.syllable));
        }
        leg.paths[who] = path_of(way.steps, asked.seconds, who);
        for (int other : { 0, 1 }) {
            Walk astray = walk;
            astray.now = 0.0;
            std::vector<Step> steps;
            while (astray.now < asked.seconds) {
                steps.push_back(astray.next());
            }
            leg.others[2 * who + other] = path_of(steps, asked.seconds, who + 3 * other + 1);
            std::ignore = walk.chance.unit();
        }

        // They are there, and say what follows with one mouth.
        double at = asked.seconds + (who == asked.late ? meeting.misses : 0.0);
        const double leaves = asked.seconds + meeting.chord * asked.stays;
        for (int i = first; i <= first + together; ++i) {
            const auto& own = words.all[i];
            const size_t begins = words.head(own, 0.14);
            leg.cues.push_back({ .at = std::max(at - words.seconds(begins, own.opens), 0.0),
                .who = who,
                .piece = { .from = begins, .to = own.opens + words.samples(0.025) } });
            leg.cues.push_back({ .at = at, .who = who, .holds = &own, .height = note(i - first),
                .slides = i == first ? 0.10 : 0.16 });
            const double spoken_for = 0.5 * words.seconds(own.opens, own.closes);
            at = i == first ? leaves : at + meeting.word + spoken_for;
        }
        const auto& end = words.all[first + together];
        const double lets_go = at + meeting.last * asked.stays;
        leg.cues.push_back({ .at = lets_go - 0.02, .who = who, .waits = true });
        leg.cues.push_back({ .at = lets_go, .who = who,
            .piece = { .from = end.closes - words.samples(0.02), .to = end.to } });
        leg.ends = std::max(leg.ends, lets_go + 0.2);
        walk.at = first + together + 1;
        walk.now = 0.0;
        walk.chance.seed(walk.chance.index(1U << 30U) + who);
    }
    std::ranges::stable_sort(leg.cues, {}, &Cue::at);
    return leg;
}
