#pragma once

#include "voices.hpp"

/** @brief Where they are, and the ways that were found so far. */
struct Rendezvous {
    Voices voices;
    const Words* words {};
    std::array<Walk, crowd.count> walks;
    std::list<Leg> legs; ///< the last ones are kept, to be seen
    int number {};
    std::function<void(const Leg&)> live;
    std::function<void()> stop; ///< in the middle of a word or not

    void takes(const Words& said)
    {
        words = &said;
        for (int who = 0; who < crowd.count; ++who) {
            walks[who] = { .words = words, .who = who, .at = 3 * who,
                .chance = Kinesis::Stochastic::Stochastic {} };
        }
        voices.air.takes(said);
    }

    /** @brief They will meet there, on that word, after so many seconds. */
    void meet(const Asked& asked)
    {
        stop();
        glm::vec2 from { -1.45F, -0.62F };
        if (!legs.empty()) {
            auto& before = legs.back();
            before.reached = std::clamp(voices.along() / before.asked.seconds, 0.0, 1.0);
            const float turns_off = 4.0F * before.bend * before.reached * (1.0F - before.reached);
            const auto way = before.asked.where - before.from;
            const auto beside = glm::vec2(-way.y, way.x) / std::max(glm::length(way), 1e-3F);
            from = before.from + way * before.reached + beside * turns_off;
        }
        legs.push_back(plan(walks, from, asked, ++number));
        if (legs.size() > 12) {
            legs.pop_front();
        }
        live(legs.back());
    }

    [[nodiscard]] bool done() const { return voices.done == number; }
};

/** @brief When and where they meet if nobody asks. How they get there is not written anywhere. */
inline void write_score(Kriya::EventChain& score, Rendezvous& on)
{
    const auto meet = [&](const Asked& asked, double rest) {
        score.then([&on, asked] { on.meet(asked); });
        score.when([&on] { return on.done(); }, {}).wait(rest);
    };

    // Three of them, and then all, from further away.
    meet({ .where = { -0.72F, 0.34F }, .seconds = 7.0, .phrase = 1, .voices = 3, .rests = 0.7 },
        0.5);
    meet({ .where = { 0.86F, -0.30F }, .seconds = 11.0, .phrase = 3 }, 0.3);

    // Sooner and sooner, until there is hardly a way between one meeting and the next.
    meet({ .where = { 0.30F, 0.60F }, .seconds = 5.5, .phrase = 5, .rests = 0.5, .says = 4,
             .stays = 0.6 }, 0.0);
    meet({ .where = { -0.45F, -0.12F }, .seconds = 3.4, .phrase = 13, .rests = 0.3, .says = 3,
             .stays = 0.35 }, 0.0);
    meet({ .where = { 0.12F, -0.62F }, .seconds = 2.0, .phrase = 11, .rests = 0.2, .says = 2,
             .stays = 0.2 }, 0.0);
    meet({ .where = { 0.62F, 0.12F }, .seconds = 1.2, .phrase = 2, .rests = 0.0, .says = 1,
             .stays = 0.12 }, 0.0);
    meet({ .where = { 1.22F, 0.52F }, .seconds = 0.7, .phrase = 7, .rests = 0.0, .says = 1,
             .stays = 1.6 }, 2.5);

    // One of them does not make it.
    meet({ .where = { -0.20F, 0.72F }, .seconds = 7.5, .phrase = 8, .late = 1 }, 1.5);

    // And the longest way, on which hardly anybody speaks.
    meet({ .where = { -1.22F, -0.10F }, .seconds = 19.0, .phrase = 16, .rests = 5.0 }, 6.0);
}
