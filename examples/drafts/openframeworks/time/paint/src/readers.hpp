#pragma once

#include "paint.hpp"

/** @brief Five who read what is painted, where it is painted. */
struct Readers {
    struct Ear {
        std::atomic<double> x {}, y {}, soft { 1.0 };
        double side {}, away {}, level {}, dull {};
    };

    Painting canvas;
    std::array<Throat, painting.voices> throats;
    std::array<Ear, painting.voices> ears;
    std::array<std::atomic<float>, painting.voices> loud {},
        far {}; ///< and how far in the syllable
    std::array<std::atomic<int>, painting.voices> at {}; ///< the syllable each of them is on
    std::array<std::atomic<bool>, painting.voices> sings {}; ///< the others are silent for now
    std::atomic<double> rests { 1.0 };

    std::atomic<int> taken { -1 }; ///< whom the hand has
    std::atomic<int> drawing {}; ///< the syllable that is under it
    std::atomic<double> hand_x {}, hand_y {}, bends {}; ///< octaves, from where it began

    void takes(const Words& words)
    {
        canvas.takes(words);
        for (auto& throat : throats) {
            throat = {};
            throat.voice = words.voice;
            throat.rate = words.rate;
        }
    }

    void stands(int who, double x, double y)
    {
        ears[who].x = x;
        ears[who].y = y;
    }

    /** @brief One block for each ear. */
    void speak(std::span<double> left, std::vector<double>& right)
    {
        right.assign(left.size(), 0.0);
        std::ranges::fill(left, 0.0);
        for (int who = 0; who < painting.voices; ++who) {
            auto& ear = ears[who];
            auto& throat = throats[who];
            const double step = 1.0 / throat.rate;
            const double to = std::clamp(ear.x / 1.5, -1.0, 1.0);
            const double off = Kinesis::map_clamped(ear.y.load(), -0.7, 0.9, 0.0, 0.6);
            const bool others = taken >= 0 && taken != who; // they make room for what is painted
            const double soft = ear.soft * (others ? 0.5 : 1.0);
            double sum = 0.0;
            for (size_t n = 0; n < left.size(); ++n) {
                const double sample = throat.sample();
                ear.side = Kinesis::damp(ear.side, to, 0.05, step);
                ear.away = Kinesis::damp(ear.away, off, 0.05, step);
                ear.level = Kinesis::damp(ear.level, soft, 0.06, step);
                // What is higher up is further away: softer, and the high does not get as far.
                ear.dull += (sample - ear.dull) * std::lerp(0.95, 0.14, ear.away);
                const double heard = 0.8 * ear.level * ear.dull * (1.0 - 0.6 * ear.away);
                const double side = 0.5 + 0.46 * ear.side;
                left[n] += heard * std::sqrt(1.0 - side);
                right[n] += heard * std::sqrt(side);
                sum += sample * sample;
            }
            loud[who] = std::sqrt(sum / left.size());
        }
        for (size_t n = 0; n < left.size(); ++n) {
            left[n] = Kinesis::soft_limit(left[n], 0.6, 0.9);
            right[n] = Kinesis::soft_limit(right[n], 0.6, 0.9);
        }
    }
};

inline Kriya::SampleDelay wait(double seconds)
{
    return Kriya::SampleDelay { seconds_to_samples(seconds) };
}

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
        with.ears[me].soft = said.painted ? 1.0 : 0.55; // the paint nobody touched is thinner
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
