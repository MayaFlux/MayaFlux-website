#pragma once

#include "air.hpp"
#include "leg.hpp"

/** @brief The five of them on their way, heard where they are. */
struct Voices {
    std::array<Throat, crowd.count> throats;
    /** On the word where they meet, five of the same voice are louder than five. */
    Air air { throats, { .walks = 0.08, .leaves = 0.08, .loud = 0.58 } };
    std::atomic<const Leg*> leg { nullptr };
    std::atomic<uint64_t> clock {}, begun {}; ///< samples
    std::atomic<int> met {}, done {}; ///< the number of the last leg of which that is true
    std::atomic<bool> held { false }; ///< by the hand, which keeps them on the last word

    Voices()
    {
        air.moves = [this](uint32_t frames) {
            const Leg* on = leg;
            for (int who = 0; on && who < crowd.count; ++who) {
                const auto place = on->place(who, along());
                const float far = Kinesis::map_clamped(place.y, -0.7F, 0.9F, 0.0F, 0.65F);
                air.goes(who, place.x / 1.5F, far);
            }
            clock += frames;
        };
    }

    [[nodiscard]] double along() const
    {
        return (clock - begun) / throats.front().rate;
    }
};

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
