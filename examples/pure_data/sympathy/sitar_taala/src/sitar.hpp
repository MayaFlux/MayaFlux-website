#pragma once

#include "arrival.hpp"
#include "phrases.hpp"
#include "players.hpp"

#include "MayaFlux/Nodes/Network/Operators/WalkOperator.hpp"

/** @brief One step it took, for the picture. */
struct Step {
    size_t from, to;
    double when, lasts; ///< Matras: since sam, and on the way
};

/**
 * @brief It says your phrases when they are due. Between them it wanders where you have been, and
 *        reaches the first tone of the next one in time.
 */
struct Sitar {
    std::shared_ptr<Nodes::Network::RelationNetwork> all = vega.RelationNetwork();
    std::shared_ptr<Nodes::Network::WalkOperator> walk;
    Arrival arrival { 9, 100 };
    std::vector<double> odds;
    Kinesis::Stochastic::Stochastic dice;

    std::vector<Kept> known;
    Saying now; ///< What it says or is on its way to
    int last = -1; ///< The name of the one before
    double said = -1.0; ///< Matras into the phrase. Below nothing, it is not there yet
    double due = 0.0, whole = 1.0; ///< Matras until it is, and how many there were
    size_t stop = 0;
    bool quick = false; ///< Too fast to pull a string, so every tone has its own
    double wait = 0.0; ///< Seconds until it is at the next tone
    bool goes = false;

    std::atomic<float> open { 1.0F }, run { -1.0F }; ///< How far off, and how far into the phrase
    std::atomic<int> saying { -1 }; ///< The name of it
    std::atomic<double> from { 0.0 }; ///< and where that began
    std::array<Step, 64> steps {}; ///< The last ones, over and over
    std::atomic<size_t> taken { 0 };

    explicit Sitar(const Ground& ground)
    {
        for (size_t i = 0; i < 9; ++i) {
            all->add_slot();
        }
        const auto pick = [this](std::span<const double>) {
            return Weights::weighted_pick(odds, dice);
        };
        walk = all->add<Nodes::Network::WalkOperator>(ground.worn, pick, 0U, 1U);
    }

    void go_on(Ground& ground, const Phrases& phrases, const Round& round, bool you_play,
        std::vector<String*>& strings)
    {
        const double matras = 0.01 / round.matra;
        if (said >= 0.0) {
            said += matras;
            say(ground, strings);
        } else {
            look(phrases, round);
            due -= matras;
            if (due <= 0.0) {
                begin(round, strings);
            } else {
                wander(ground, round, you_play, strings);
            }
        }
        open = said >= 0.0 ? 0.0 : std::clamp(due / whole, 0.0, 1.0);
        run = said;
        from = now.start;
        saying = said >= 0.0 ? now.phrase->name : -1;
    }

    /** @brief Where to next, if it has just been somewhere, or you have changed something. */
    void look(const Phrases& phrases, const Round& round)
    {
        const auto kept = phrases.now();
        if (kept != known || due <= 0.0) {
            known = kept;
            aim(phrases.next(round, last), round);
        }
    }

    /** @brief The next place to be. Without a phrase that is home, on sam. */
    void aim(const Saying& next, const Round& round)
    {
        now = next;
        due = round.until(next.start);
        whole = std::max(1.0, due);
    }

    void begin(const Round& round, std::vector<String*>& strings)
    {
        if (now.phrase) {
            said = 0.0;
            quick = round.matra < 0.24;
            stop = 0;
        } else if (goes && walk->current() == 1) {
            strings[1]->pluck();
            goes = false;
            wait = 0.0;
        }
    }

    /**
     * @brief One string for a whole phrase, plucked at each stop and pulled in between. When it is
     *        quick, each tone is plucked on its own string, and rings on under the next.
     */
    void say(Ground& ground, std::vector<String*>& strings)
    {
        const Phrase& phrase = *now.phrase;
        if (!quick) {
            const double hz = 293.7 * std::exp2(phrase.pitch(said, ground));
            strings[9]->tune(hz);
            strings[10]->tune(hz);
        }
        if (stop < phrase.stops.size() && said >= phrase.stops[stop].when) {
            const auto& [when, tone] = phrase.stops[stop];
            if (quick) {
                strings[tone]->pluck(stop % 2 == 0 ? 0.95 : 0.7); // out, and back
            } else {
                strings[9]->pluck(stop == 0 ? 0.62 : 0.45);
                strings[10]->pluck(stop == 0 ? 0.62 : 0.45);
            }
            if (stop > 0 && phrase.stops[stop - 1].tone != tone) {
                ground.wear(phrase.stops[stop - 1].tone, tone, 0.3); // so it may wander here too
            }
            ++stop;
        }
        if (said >= now.lasts) {
            walk->jump(phrase.stops[stop - 1].tone);
            last = phrase.name;
            now = {};
            said = -1.0;
            due = 0.0;
            goes = false;
            wait = 0.0;
        }
    }

    /** @brief On from tone to tone, unless you are playing: then it leaves you the room. */
    void wander(const Ground& ground, const Round& round, bool you_play,
        std::vector<String*>& strings)
    {
        wait -= 0.01;
        if (wait > 0.0) {
            return;
        }
        const size_t from = walk->current();
        if (goes && !you_play && due * round.matra > 0.06) {
            strings[from]->pluck(0.55);
        }
        goes = false;
        wait = 0.1;
        if (you_play) {
            return;
        }

        const double seconds = due * round.matra;
        const size_t left = std::max(1.0, std::round(4.0 * due));
        const size_t home = now.phrase ? now.phrase->stops.front().tone : 1;
        const auto row = ground.ways.row(from);
        odds.assign(row.begin(), row.end());
        double quarter = 0.25 * round.matra;
        if (left <= arrival.most) {
            arrival.prepare(ground.ways, ground.far, home);
            const auto in_time = arrival.odds(ground.ways, ground.far, from, left);
            if (std::ranges::max(in_time) > 0.0) {
                odds = in_time;
                quarter = seconds / left;
            }
        }
        const size_t to = walk->advance();
        if (quarter * ground.far.get(from, to) > seconds + 0.01) {
            walk->jump(from); // too far to go now, and the phrase begins without it
            return;
        }
        wait = quarter * ground.far.get(from, to);
        goes = to != from;
        if (goes) {
            steps[taken % steps.size()] = { from, to, round.at, wait / round.matra };
            ++taken;
        }
    }

    /** @brief Nowhere to go from here, so begin where you were. */
    void lost(const Ground& ground, size_t where)
    {
        if (!goes && said < 0.0 && ground.ways.get(walk->current(), walk->current()) <= 0.0) {
            walk->jump(where);
        }
    }
};
