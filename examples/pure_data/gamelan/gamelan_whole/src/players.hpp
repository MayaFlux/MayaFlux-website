#pragma once

#include "gamelan.hpp"

/** @brief How somebody keeps with the others: a little early or late, and never for long. */
struct Lean {
    double about {}, strays {};
    double late {};

    double next()
    {
        late = about + 0.86 * (late - about) + get_uniform_random(-strays, strays);
        return late;
    }
};

Kriya::SampleDelay wait(double seconds)
{
    return Kriya::SampleDelay { seconds_to_samples(seconds) };
}

/** @brief Holds the pace a thousand times a second. */
Vruta::SoundRoutine leads(Gamelan& with)
{
    co_await Kriya::GetAudioPromise {};
    while (!with.lead.over) {
        with.lead.moment(0.001);
        co_await wait(0.001);
    }
}

/** @brief The line itself, on three sizes of the same instrument. */
Vruta::SoundRoutine carries(Gamelan& with, Instrument& on, Lean lean)
{
    co_await Kriya::GetAudioPromise {};
    for (int next = 1; !with.lead.over; ++next) {
        const double late = lean.next();
        while (with.lead.place < next + late / with.lead.takes) {
            co_await wait(0.001);
        }
        const double weight = next % 4 == 0 ? 1.12 : 1.0;
        on.strike(with.lead.note(next), weight * get_uniform_random(0.75, 1.0));
    }
}

/**
 * @brief The quick one. It takes two notes of the line at a time and goes round them, as often as
 * there is room, so that it is always already on the way to where the line will arrive.
 */
Vruta::SoundRoutine goes_between(Gamelan& with, Instrument& on, Lean lean, bool pots)
{
    co_await Kriya::GetAudioPromise {};
    for (int pair = 0; !with.lead.over; ++pair) {
        while (with.lead.place < 2.0 * pair + 0.25) {
            co_await wait(0.001);
        }
        const int first = with.lead.note(2 * pair + 1);
        const int second = with.lead.note(2 * pair + 2);
        const int fills = pots ? std::max(with.lead.fills / 2, 1) : with.lead.fills;

        for (int step = 0; step < 2 * fills; ++step) {
            const double at = 2.0 * pair + (step + 1.0) / fills;
            const double late = lean.next();
            while (with.lead.place < at + late / with.lead.takes) {
                co_await wait(0.001);
            }
            const bool one_each = pots || fills == 1;
            const bool now = one_each ? step % 2 == 0 : step / 2 % 2 == 0;
            const bool rests = pots && fills > 1 && step % 4 == 3 && step + 1 < 2 * fills;
            if (!rests) {
                on.strike(now ? first : second, get_uniform_random(0.6, 1.0), !pots);
            }
        }
    }
}

/** @brief Whoever marks the way to the gong. Nothing here is a first beat, only how near it is. */
Vruta::SoundRoutine marks(Gamelan& with, Lean lean)
{
    co_await Kriya::GetAudioPromise {};
    for (int next = 1; !with.lead.over; ++next) {
        const int left = (16 - next % 16) % 16; // notes until the gong
        const double late = lean.next() + (left == 0 ? 0.045 : 0.0);
        while (with.lead.place < next + late / with.lead.takes) {
            co_await wait(0.001);
        }
        const int tone = with.lead.note(next);
        if (left == 0) {
            with.gong.strike(-1, 1.0, false);
            with.kenong.strike(tone, 0.9, false);
        } else if (left % 4 == 0) {
            with.kenong.strike(tone, 0.85, false);
        } else if (left % 4 == 2 && left != 14) {
            with.kempul.strike(tone, 0.8, false);
        } else if (left % 2 == 1) {
            with.kethuk.strike(1, 0.55, false);
        }
    }
}
