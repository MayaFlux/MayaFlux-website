#pragma once

#include "MayaFlux/MayaFlux.hpp"

constexpr struct {
    int voices = 5;
    int numbers = 10;
    double word = 0.45; ///< seconds a spoken number takes
    std::array<double, 5> paces { 0.62, 0.78, 0.93, 1.08, 1.27 }; ///< seconds from one to the next
} crowd;

/** What the voices have to do with each other. */
enum class Ties : uint8_t { NONE, TOGETHER, HAND_ON, FIRST_WINS, OVERTAKEN, NESTED };

/**
 * @brief Five who count, and what they wait for.
 *
 * Each of them is the same few lines, `counts` below. Only `may` differs between the ties, and it
 * can be changed while they are in the middle of it.
 */
struct Count {
    struct Voice {
        int told {}; ///< how many numbers so far, over all rounds
        int came {}; ///< when it said its last one, as a place in the order of everything said
        double mood { 1.0 }; ///< how it feels this round, against its usual pace
        bool ready {}, go {};
    };

    std::array<Voice, crowd.voices> voices;
    std::atomic<Ties> wanted { Ties::NONE };
    Ties ties { Ties::NONE };
    int turn {}, line {}, spoken {};
    std::array<std::atomic<double>, crowd.voices> stretch; ///< how long everything feels to each
    bool resting {}; ///< somebody has won and is still being heard

    std::function<void(int who, int number)> say;
    std::function<void(int who)> hush;

    Count() { std::ranges::for_each(stretch, [](auto& own) { own = 1.0; }); }

    /** Takes up new ties. What everybody has counted so far stays. */
    void follow()
    {
        if (ties == wanted) {
            return;
        }
        ties = wanted;
        resting = false;
        line = 0;
        for (auto& voice : voices) {
            voice.told %= crowd.numbers;
            voice.go = false;
            line = std::max(line, voice.told);
        }
    }

    /** Lets some of them speak as soon as all of them are there. */
    void meet(int first, int last)
    {
        const std::span group { voices.begin() + first, voices.begin() + last };
        const int most = std::ranges::max(group, {}, &Voice::told).told;
        if (std::ranges::all_of(group, [most](auto& v) { return v.ready && v.told == most; })) {
            for (auto& voice : group) {
                voice.go = true;
            }
        }
        for (auto& voice : group) { // whoever is behind catches up at their own pace
            voice.go = voice.go || (voice.ready && voice.told < most);
        }
    }

    /** Whether somebody who has drawn breath may speak. */
    bool may(int me)
    {
        follow();
        switch (ties) {
        case Ties::TOGETHER:
            meet(0, crowd.voices);
            return voices[me].go;
        case Ties::HAND_ON:
            return turn == me;
        case Ties::FIRST_WINS:
            return !resting;
        case Ties::NESTED:
            if (me >= 2 && resting) {
                meet(2, crowd.voices);
            }
            return me < 2 ? !resting : voices[me].go;
        default:
            return true;
        }
    }

    void start_over(int who)
    {
        voices[who].told = 0;
        voices[who].mood = get_uniform_random(0.75, 1.25);
        hush(who);
    }

    void speak(int me)
    {
        auto& voice = voices[me];
        voice.ready = voice.go = false;
        if (ties == Ties::HAND_ON) {
            voice.told = line++;
        }
        if (ties == Ties::OVERTAKEN && voice.told % crowd.numbers > 0) {
            for (int who = 0; who < crowd.voices; ++who) {
                const auto& other = voices[who];
                const bool level = other.told % crowd.numbers == voice.told % crowd.numbers;
                if (who != me && level && other.came < voice.came) {
                    start_over(who);
                }
            }
        }
        const int number = voice.told++ % crowd.numbers;
        voice.came = ++spoken;
        say(me, number);

        const int racing = ties == Ties::FIRST_WINS ? crowd.voices : ties == Ties::NESTED ? 2 : 0;
        if (me < racing && number == crowd.numbers - 1) {
            resting = true;
            for (int who = 0; who < racing; ++who) {
                if (who != me) {
                    start_over(who);
                }
            }
            voice.told = 0;
        }
    }

    /** The word is over. */
    void done(int me)
    {
        if (ties == Ties::HAND_ON && turn == me) {
            turn = (me + 1) % crowd.voices;
        }
        if ((ties == Ties::FIRST_WINS && voices[me].told == 0) || (ties == Ties::NESTED && me >= 2)) {
            resting = false;
        }
    }
};

/** One who counts. */
inline Vruta::SoundRoutine counts(Count& count, int me)
{
    auto& self = co_await Kriya::GetAudioPromise {};
    co_await Kriya::SampleDelay { 1 };
    while (!self.should_terminate) {
        const double breath = crowd.paces[me] * count.voices[me].mood * get_uniform_random(0.94, 1.06);
        const double pause = std::max(breath - crowd.word, 0.02) * count.stretch[me];
        co_await Kriya::SampleDelay { seconds_to_samples(pause) };

        count.voices[me].ready = true;
        while (!self.should_terminate && !count.may(me)) {
            co_await Kriya::SampleDelay { 32 };
        }
        if (self.should_terminate) {
            break;
        }
        count.speak(me);
        co_await Kriya::SampleDelay { seconds_to_samples(crowd.word * count.stretch[me]) };
        count.done(me);
    }
}
