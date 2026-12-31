#pragma once

#include "picture.hpp"
#include "players.hpp"

/** @brief How somebody leads who is alone with it: open it slowly, close it, and come to rest. */
double leads_itself(double place)
{
    const std::vector<glm::dvec2> bends { { 0.0, 0.33 }, { 15.0, 0.36 }, { 22.0, 0.60 },
        { 32.0, 0.92 }, { 40.0, 1.55 }, { 58.0, 1.50 }, { 64.0, 0.62 }, { 74.0, 0.36 },
        { 80.0, 1.30 } };
    for (size_t i = 1; i < bends.size(); ++i) {
        if (place < bends[i].x) {
            const auto from = bends[i - 1], to = bends[i];
            return std::lerp(from.y, to.y, (place - from.x) / (to.x - from.x));
        }
    }
    return bends.back().y;
}

/** @brief The gamelan, whoever plays it, and the hand that may lead. */
struct Evening {
    Gamelan gamelan { sets[0] };
    std::atomic<bool> held {}; ///< the hand has the pace
    std::atomic<double> pace { 0.33 };
    std::optional<Key> under; ///< the key under the hand
    size_t set {};

    /** @brief Everybody sits down and it starts from the first note. */
    void begins()
    {
        auto& all = gamelan;
        all.lead = {};
        schedule_task("asks", asks(), true);
        schedule_task("leads", leads(all), true);
        schedule_task("slenthem", carries(all, all.slenthem, { 0.012, 0.006 }), true);
        schedule_task("demung", carries(all, all.demung, { 0.0, 0.007 }), true);
        schedule_task("saron", carries(all, all.saron, { 0.004, 0.008 }), true);
        schedule_task("peking", goes_between(all, all.peking, { 0.006, 0.007 }, false), true);
        schedule_task("bonang", goes_between(all, all.bonang, { -0.008, 0.008 }, true), true);
        schedule_task("marks", marks(all, { 0.010, 0.006 }), true);
    }

    /** @brief Asks for the pace: the hand's if there is one, and otherwise its own. */
    Vruta::SoundRoutine asks()
    {
        co_await Kriya::GetAudioPromise {};
        auto& lead = gamelan.lead;
        while (!lead.over) {
            lead.wants = held ? pace.load() : leads_itself(lead.place);
            lead.over = !held && lead.place > 80.3;
            co_await wait(0.01);
        }
    }

    /** @brief From one side of the floor to the other the line opens three times over. */
    void leads_from(glm::vec2 at)
    {
        pace = 0.30 * std::exp2(3.0 * std::clamp(0.5 + at.x / 3.2, 0.0, 1.0));
    }

    /** @brief The hand comes down, on a key or on the floor. */
    void presses(glm::vec2 at)
    {
        if (const auto key = key_at(at)) {
            gamelan.all[key->row]->hit(key->which, 1.0);
        } else {
            leads_from(at);
            held = true;
        }
    }

    void other_set()
    {
        set = 1 - set;
        gamelan.tune(sets[set]);
    }
};
