#pragma once

#include "paint.hpp"

/** @brief Five who read what is painted, where it is painted. */
struct Readers {
    Painting canvas;
    std::array<Throat, painting.voices> throats;
    Air air { throats, {} };
    std::array<std::atomic<double>, painting.voices> soft { 1.0, 1.0, 1.0, 1.0, 1.0 };
    std::array<std::atomic<float>, painting.voices> far {}; ///< in the syllable
    std::array<std::atomic<int>, painting.voices> at {}; ///< the syllable each of them is on
    std::array<std::atomic<bool>, painting.voices> sings {}; ///< the others are silent for now
    std::atomic<double> rests { 1.0 };

    std::atomic<int> taken { -1 }; ///< whom the hand has
    std::atomic<int> drawing {}; ///< the syllable that is under it
    std::atomic<double> hand_x {}, hand_y {}, bends {}; ///< octaves, from where it began

    Readers()
    {
        air.moves = [this](uint32_t) {
            for (int who = 0; who < painting.voices; ++who) { // they make room for what is painted
                const bool other = taken >= 0 && taken != who;
                air.places[who].soft = soft[who] * (other ? 0.5 : 1.0);
            }
        };
    }

    void takes(const Words& words)
    {
        canvas.takes(words);
        air.takes(words);
    }

    /** @brief What is higher up is further away. */
    void stands(int who, double x, double y)
    {
        air.goes(who, x / 1.5, Kinesis::map_clamped(y, -0.7, 0.9, 0.0, 0.6));
    }
};

/**
 * @brief One of the five, who reads their line for as long as there is one.
 *
 * What was not touched is said as it was spoken. What was painted is said where it was put, for as
 * long as the hand was there, and it rises and falls as the stroke does. While the hand has them
 * they are under the brush, and stay on a vowel until it goes on.
 */
inline Vruta::SoundRoutine reads(Readers& with, int me)
{
    co_await Kriya::GetAudioPromise {};
    Throat& throat = with.throats[me];
    const Words& words = *with.canvas.words;
    const double own_speed = painting.all[me].speed;
    const auto taken = [&with, me] { return with.taken == me; };
    int at = 0;
    co_await wait(0.2 + 0.31 * me);

    for (;;) {
        if (taken()) {
            const int drawn = with.drawing;
            at = drawn % painting.words;
            with.at[me] = at;
            const auto& own = with.canvas.word(me, at);
            const size_t head = words.head(own, 0.12);
            const auto& partials = painting.all[me].partials;
            const double note = with.canvas.low * partials[at % partials.size()];
            throat.say({ .from = head, .to = own.opens + words.samples(0.025) });
            co_await wait(words.seconds(head, own.opens));
            do { // at least a little of it, however quick the hand is
                with.stands(me, with.hand_x, with.hand_y);
                throat.hold(own, note * std::exp2(with.bends), 0.07);
                co_await wait(0.02);
            } while (taken() && with.drawing == drawn);
            throat.say({ .from = own.closes - words.samples(0.02), .to = own.to });
            co_await wait(std::min(words.seconds(own.closes, own.to), 0.06));
            at = (at + 1) % painting.words;
            continue;
        }
        if (!with.sings[me]) {
            co_await wait(0.05);
            continue;
        }

        const auto& own = with.canvas.word(me, at);
        auto& said = with.canvas.said[me][at];
        const double lasts = said.lasts, height = said.height;
        with.at[me] = at;
        with.soft[me] = said.painted ? 1.0 : 0.55; // the paint nobody touched is thinner
        const size_t head = words.head(own, 0.14);
        const double before = said.painted ? words.seconds(head, own.opens) : lasts;
        if (said.painted) {
            throat.say({ .from = head, .to = own.opens + words.samples(0.025) });
        } else {
            throat.say({ .from = own.from, .to = own.to, .speed = own_speed });
        }
        const double whole = said.painted ? std::max(lasts, before + 0.1) : lasts;
        double now = 0.0;
        while (now < whole && !taken()) {
            const double far = now / whole;
            with.far[me] = far;
            with.stands(
                me, std::lerp(said.from_x, said.to_x, far), std::lerp(said.from_y, said.to_y, far));
            if (height > 0.0 && now >= before) {
                throat.hold(own, height * std::exp2(said.rises * far), 0.08);
            }
            const double step = std::min(0.02, whole - now);
            co_await wait(step);
            now += step;
        }
        if (taken()) {
            continue;
        }
        if (height > 0.0) {
            throat.say({ .from = own.closes - words.samples(0.02), .to = own.to });
            co_await wait(std::min(words.seconds(own.closes, own.to), 0.09));
            ++said.times;
        }
        const bool ends = ++at == painting.words;
        at %= painting.words;
        const double rest = ends ? 1.4 + 0.5 * me : own.last ? 0.45 : 0.0;
        for (double left = rest * with.rests; left > 0.0 && !taken(); left -= 0.05) {
            co_await wait(0.05);
        }
    }
}
