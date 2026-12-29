#pragma once

#include "leg.hpp"

/** @brief The five of them on their way, heard where they are. */
struct Voices {
    struct Ear {
        double side {}, away {}, dull {};
    };
    std::array<Throat, crowd.count> throats;
    std::array<Ear, crowd.count> ears;
    std::array<std::atomic<float>, crowd.count> loud {};
    std::atomic<const Leg*> leg { nullptr };
    std::atomic<uint64_t> clock {}, begun {}; ///< samples
    std::atomic<int> met {}, done {}; ///< the number of the last leg of which that is true
    std::atomic<bool> held { false }; ///< by the hand, which keeps them on the last word

    [[nodiscard]] double along() const
    {
        return (clock - begun) / throats.front().rate;
    }

    void takes(const Words& words)
    {
        for (auto& throat : throats) {
            throat = {};
            throat.voice = words.voice;
            throat.rate = words.rate;
        }
    }

    /** @brief One block for each ear. */
    void speak(std::span<double> left, std::vector<double>& right)
    {
        right.assign(left.size(), 0.0);
        std::ranges::fill(left, 0.0);
        const Leg* on = leg;
        for (int who = 0; who < crowd.count; ++who) {
            auto& ear = ears[who];
            auto& throat = throats[who];
            const auto place = on ? on->place(who, along()) : glm::vec2(0.0F);
            const double to = std::clamp(place.x / 1.5F, -1.0F, 1.0F);
            const double far = Kinesis::map_clamped(place.y, -0.7F, 0.9F, 0.0F, 0.65F);
            const double step = 1.0 / throat.rate;
            double sum = 0.0;
            for (size_t n = 0; n < left.size(); ++n) {
                const double sample = throat.sample();
                ear.side = Kinesis::damp(ear.side, to, 0.08, step);
                ear.away = Kinesis::damp(ear.away, far, 0.08, step);
                // Far is softer, and the high does not get as far as the low.
                ear.dull += (sample - ear.dull) * std::lerp(0.95, 0.14, ear.away);
                const double heard = 0.58 * ear.dull * (1.0 - 0.6 * ear.away);
                const double side = 0.5 + 0.46 * ear.side;
                left[n] += heard * std::sqrt(1.0 - side);
                right[n] += heard * std::sqrt(side);
                sum += sample * sample;
            }
            loud[who] = std::sqrt(sum / left.size());
        }
        // On the word where they meet, five of the same voice are louder than five.
        for (size_t n = 0; n < left.size(); ++n) {
            left[n] = Kinesis::soft_limit(left[n], 0.6, 0.9);
            right[n] = Kinesis::soft_limit(right[n], 0.6, 0.9);
        }
        clock += left.size();
    }
};

inline Kriya::SampleDelay wait(double seconds)
{
    return Kriya::SampleDelay { seconds_to_samples(seconds) };
}

/** @brief Lives through what was found, one cue after the other. */
inline Vruta::SoundRoutine lives(Voices& with, const Leg& leg)
{
    co_await Kriya::GetAudioPromise {};
    with.begun = with.clock.load();
    with.leg = &leg;
    uint64_t now = 0;
    bool met = false;
    for (const auto& cue : leg.cues) {
        const uint64_t at = seconds_to_samples(cue.at);
        if (at > now) {
            co_await Kriya::SampleDelay { at - now };
            now = at;
        }
        if (!met && cue.at >= leg.asked.seconds) {
            met = true;
            with.met = leg.number;
        }
        auto& throat = with.throats[cue.who];
        if (cue.waits) {
            while (with.held) {
                co_await wait(0.01);
            }
        } else if (cue.holds) {
            throat.hold(*cue.holds, cue.height, cue.slides);
        } else {
            throat.say(cue.piece);
        }
    }
    co_await wait(0.2);
    with.done = leg.number;
}
