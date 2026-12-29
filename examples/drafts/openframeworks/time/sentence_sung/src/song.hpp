#pragma once

#include "choir.hpp"

/** @brief What can become of a phrase. */
enum class Way : uint8_t {
    CAUGHT, ///< one says it and cannot leave the last vowel, and the others join
    SUNG, ///< by all of them, who wait for each other at every syllable
    SCATTERED, ///< in pieces, from anywhere
    SAGS, ///< until it stands, and back again
    PASSED, ///< through the room, from one to the next
    ALONE, ///< by one, over those who are still there from before
};

/** @brief The order of things, and the chords. */
constexpr struct {
    std::array<Way, 8> ways { Way::PASSED, Way::ALONE, Way::SCATTERED, Way::SUNG, Way::SAGS,
        Way::ALONE, Way::PASSED, Way::CAUGHT };
    /** Partials of one low note, which is never sung itself. */
    std::array<std::array<double, room.singers>, 5> chords { { { 2, 3, 4, 5, 7 }, { 2, 3, 4, 6, 9 },
        { 3, 4, 5, 7, 9 }, { 2, 4, 5, 6, 7 }, { 3, 4, 6, 7, 11 } } };
    /** Where the low note goes, from one syllable to the next. */
    std::array<double, 6> moves { 1.0, 1.0, 8.0 / 9.0, 1.0, 7.0 / 8.0, 4.0 / 5.0 };
    double low { 54.0 }; ///< about how low it is, before it is tuned to who is speaking
} song;

inline Way way_of(const Words& words, int phrase)
{
    const auto [first, last] = words.phrases[phrase];
    if (phrase == 0) {
        return Way::CAUGHT;
    }
    const bool ends = phrase + 1 == std::ssize(words.phrases);
    return ends || last - first < 3 ? Way::SUNG : song.ways[(phrase - 1) % song.ways.size()];
}

/** @brief The height somebody sings at, taken from how the phrase was spoken. */
inline double height(const Words& words, int phrase, int syllable, int who)
{
    const double spoken = words.all[words.phrases[phrase].first].pitch;
    const double low = spoken / std::max(std::round(spoken / song.low), 1.0);
    return low * song.moves[(syllable + phrase) % song.moves.size()]
        * song.chords[(syllable + 2 * phrase) % song.chords.size()][who];
}

inline Kriya::SampleDelay wait(double seconds)
{
    return Kriya::SampleDelay { seconds_to_samples(seconds) };
}

/** @brief One of the five, from the first phrase to the last, and again. */
inline Vruta::SoundRoutine sings(Choir& with, int me, const Words& words)
{
    co_await Kriya::GetAudioPromise {};
    Throat& throat = with.five[me];
    const size_t into = words.samples(0.025); // the vowel, before it is held
    const size_t out_of = words.samples(0.02);
    const int phrases = std::ssize(words.phrases);
    int step = 0;
    co_await wait(0.8);

    for (int phrase = 0;; phrase = (phrase + 1) % phrases) {
        const auto [first, last] = words.phrases[phrase];
        const auto& begins = words.all[first];
        const auto& ends = words.all[last];
        const Way way = way_of(words, phrase);
        const bool over = phrase + 1 == phrases;
        const bool stays_behind = !over && way_of(words, phrase + 1) == Way::ALONE;
        const int early = (me + phrase) % room.singers; // who comes first is another one each time
        const double turned = phrase % 2 == 0 ? 1.0 : -1.0; // and the other side of the room

        int from = last; // some ways end with the last syllable, sung by all
        switch (way) {
        case Way::SUNG: // close together on one side, and in the end all over the room
            if (over) {
                with.goes(me, 0.48 * (me - 2), 0.0);
            } else {
                with.goes(me, 0.16 * (me - 2) - 0.62 * turned, 0.15);
            }
            from = first;
            break;

        case Way::PASSED: { // each keeps theirs while the next ones come in
            int mine = -9;
            for (int s = first; s <= last + 3; ++s) {
                if (s - mine == 3) {
                    throat.lets_go();
                }
                if (s > last) {
                    co_await wait(0.45);
                    continue;
                }
                const auto& own = words.all[s];
                const size_t head = words.head(own, 0.14);
                if ((s + phrase) % room.singers == me) {
                    const double along = 1.0 * (s - first) / std::max(last - first, 1);
                    with.goes(me, turned * (2.0 * along - 1.0), 0.25 * (s % 3));
                    throat.say({ .from = head, .to = own.opens + into });
                    mine = s;
                }
                co_await wait(words.seconds(head, own.opens));
                if (mine == s) {
                    const int part = (s * 2 + phrase) % room.singers;
                    throat.hold(own, height(words, phrase, first + (s - first) / 4, part), 0.14);
                }
                double stays = 0.24 + 0.7 * words.seconds(own.opens, own.closes);
                for (; stays > 0.0 || with.held; stays -= 0.02) {
                    co_await wait(0.02);
                }
            }
            from = last + 1;
            break;
        }

        case Way::ALONE: // close by, and walking across
            from = last + 1;
            if (early != 0) {
                co_await wait(0.6 + 0.24 * early * (last - first + 1));
                throat.lets_go();
                break;
            }
            with.goes(me, -0.8 * turned, 0.0);
            co_await wait(0.7);
            for (int s = first; s <= last; ++s) {
                const auto& own = words.all[s];
                const size_t head = words.head(own, 0.14);
                with.goes(me, turned * (1.5 * (s - first + 1) / (last - first + 1) - 0.8), 0.0);
                throat.say({ .from = head, .to = own.opens + into });
                co_await wait(words.seconds(head, own.opens));

                // It starts where it was spoken, goes up to the note, and a long one sinks again.
                const double longer = s == last || own.last ? 1.5 : 0.0;
                const double sung = height(words, phrase, first, 2 + (s * s + phrase) % 3);
                double stays = 0.12 + 1.1 * words.seconds(own.opens, own.closes) + longer;
                for (; stays > 0.0 || with.held; stays -= 0.02) {
                    const bool sinks = stays < 0.5 * longer;
                    throat.hold(own, sinks ? 0.84 * sung : sung, 0.12 + 0.3 * longer);
                    co_await wait(0.02);
                }
                throat.say({ .from = own.closes - out_of, .to = own.to });
                const double rest = s % 3 == 2 ? 0.35 : 0.0;
                co_await wait(std::min(words.seconds(own.closes, own.to), 0.12) + rest);
            }
            break;

        case Way::CAUGHT: // the others come from across
            with.goes(me, turned * (early == 0 ? 0.85 : 0.55 - 0.36 * early), 0.14 * early);
            if (early == 0) {
                throat.say({ .from = begins.from, .to = ends.opens + words.samples(0.03) });
            }
            co_await wait(words.seconds(begins.from, ends.opens) + 0.03 + 0.5 * early);
            break;

        case Way::SCATTERED: // each has every fifth syllable, said more often the higher it is
            for (int s = first; s < last; ++s) {
                const auto& own = words.all[s];
                const int wished = std::lround(2.6 * own.pitch / begins.pitch);
                const int often = std::clamp(wished, 1, 5);
                const double whole = words.seconds(own.from, own.to);
                for (int time = 0; time < often; ++time) {
                    const double part = whole * std::pow(0.62, time);
                    if ((s + phrase) % room.singers == me) { // each time from somewhere else
                        with.goes(me, get_uniform_random(-1.0, 1.0), 0.2 * time);
                        throat.say({ .from = own.from, .to = own.from + words.samples(part),
                            .speed = 1.0 + 0.07 * time, .loud = 0.9, .backwards = time % 3 == 2 });
                    }
                    co_await wait(0.8 * std::max(part, 0.055));
                }
            }
            break;

        case Way::SAGS: // each a little slower, and they cross while they sink
            with.goes(me, 0.5 * (early - 2), 0.0);
            co_await wait(0.17 * early);
            throat.say({ .from = begins.from, .to = ends.closes, .speed = 1.1 - 0.08 * early,
                .bends = 0.4 + 0.07 * early, .loud = 0.7 });
            with.goes(me, -0.5 * (early - 2), 0.8);
            while (throat.busy()) {
                co_await wait(0.01);
            }
            with.goes(me, 0.45 * (me - 2), 0.0);
            throat.say({ .from = ends.from, .to = ends.to, .speed = 0.7, .bends = 1.6, .loud = 0.6,
                .backwards = true });
            while (throat.busy()) {
                co_await wait(0.01);
            }
            break;
        }

        for (int s = from; s <= last; ++s) {
            const auto& own = words.all[s];
            const double before = std::clamp(words.seconds(own.from, own.opens), 0.03, 0.12);
            const size_t head = own.opens - std::min(own.opens, words.samples(before));

            // Whoever is there says the beginning again, and sooner each time, until all are.
            const bool stammers = from == first && (s + phrase) % room.singers == me;
            for (int time = 0; stammers && time < 1 + (s + phrase) % 4; ++time) {
                throat.say({ .from = head, .to = own.opens + out_of, .speed = 1.0 + 0.05 * time,
                    .loud = 0.75 });
                co_await wait(0.17 * std::pow(0.8, time));
            }
            with.at[me] = ++step;
            while (!with.here(step)) {
                co_await wait(0.004);
            }

            // Then they are caught on the vowel, and find each other.
            co_await wait(0.03 * early);
            throat.say({ .from = head, .to = own.opens + into });
            const double sung = height(words, phrase, s, me);
            double stays = s == last ? 2.4 : 0.4 + 1.3 * words.seconds(own.opens, own.closes);
            for (; stays > 0.0 || with.held; stays -= 0.02) {
                const double wide = std::exp2(0.3 * with.opens * (me - 1.5));
                throat.hold(own, sung * wide, s == last ? 0.55 : 0.25);
                co_await wait(0.02);
            }
            if (over && s == last) {
                co_await wait(1.3 * early); // and in the end they leave one by one
            }
            if (s == last && stays_behind && (me + phrase + 1) % room.singers != 0) {
                with.goes(me, 0.7 * turned + 0.12 * (me - 2), 0.7); // the next line is another's
                continue;
            }
            throat.say({ .from = own.closes - out_of, .to = own.to });
            co_await wait(0.1);
        }
        with.at[me] = ++step;
        while (!with.here(step)) {
            co_await wait(0.004);
        }
        co_await wait(over ? 5.8 : 0.45);
    }
}
