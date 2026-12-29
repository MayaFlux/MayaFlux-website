#pragma once

#include "air.hpp"

/** @brief Who is there. */
constexpr struct {
    int count { 5 };
    double heard { 0.04 }; ///< seconds by which a pitch is judged
} voices;

/** @brief Five of the same person. They share a voice, a chord and nothing else. */
struct Choir {
    /** @brief What somebody is doing, for whoever wants to look. */
    struct Seen {
        std::atomic<float> loud {}, pitch { 100.0F }, sure {}, hiss {};
    };

    std::array<Throat, voices.count> five;
    std::array<int, voices.count> at {}; ///< how far each has got, so that they can wait
    std::array<Seen, voices.count> seen;
    Air air { five,
        { .walks = 0.16, .leaves = 0.4, .far = 0.62, .dull = 0.10, .loud = 0.85 } };
    std::atomic<bool> held { false }; ///< by the hand: whoever is on a vowel stays on it
    std::atomic<double> opens { 0.0 }; ///< the hand spreads the chord, or closes it

    Choir()
    {
        air.hears = [this](int who, std::span<const double> voice) { look(who, voice); };
    }

    void takes(const Words& words)
    {
        air.takes(words);
        at = {};
    }

    /** @brief Lets all of them fall silent, wherever they are. */
    void hush()
    {
        for (auto& throat : five) {
            throat.lets_go();
            throat.say({});
        }
    }

    /** @brief Whether all of them have come as far as this. */
    [[nodiscard]] bool here(int step) const { return std::ranges::min(at) >= step; }

    void goes(int who, double to, double far) { air.goes(who, to, far); }

private:
    /** @brief Hears what somebody really sang, and not what they were asked to. */
    void look(int who, std::span<const double> voice)
    {
        auto& past = lately[who];
        for (const double sample : voice) {
            past.push(sample);
        }
        const auto all = past.linearized_view();
        std::vector<double> near(all.size() / speech.skips);
        for (size_t i = 0; i < near.size(); ++i) {
            near[i] = all[i * speech.skips];
        }

        auto& own = seen[who];
        own.loud = Discrete::rms(all, 1, all.size(), all.size()).front();
        own.hiss = hiss_of(all);
        const auto turn = Kinesis::estimate_period(
            near, speech.skips / five[who].rate, 1.0 / 700.0, 1.0 / speech.lowest);
        const bool sings = own.loud > speech.faint;
        own.sure = sings ? turn.strength : 0.0;
        if (sings && turn.strength > speech.sure) {
            own.pitch = 1.0 / turn.period;
        }
    }

    std::vector<Memory::HistoryBuffer<double>> lately { voices.count,
        Memory::HistoryBuffer<double>(seconds_to_samples(voices.heard)) };
};
