#pragma once

#include "sheet.hpp"
#include "throat.hpp"

/** @brief Somebody who reads, and where on the sheet. */
struct Reader {
    glm::vec2 home;
    double speed; ///< so that some are larger and some are smaller
    std::array<double, 3> partials; ///< of one low note, which is never sung itself
};

constexpr struct {
    int count { 5 };
    std::array<Reader, 5> all { {
        { { -1.05F, 0.42F }, 0.92, { 4, 5, 6 } },
        { { 0.42F, 0.58F }, 1.12, { 5, 6, 7 } },
        { { -0.22F, -0.16F }, 1.0, { 4, 6, 5 } },
        { { 1.18F, -0.24F }, 0.84, { 3, 4, 5 } },
        { { -0.78F, -0.66F }, 1.06, { 7, 8, 9 } },
    } };
    double low { 54.0 }; ///< about how low the note is that everybody is tuned to
    std::array<double, 5> moves { 1.0, 8.0 / 9.0, 1.0, 4.0 / 5.0, 7.0 / 8.0 };
} circle;

/** @brief What a fold does to somebody who is reading in it. */
constexpr struct {
    double drags { 0.55 }; ///< octaves slower and lower, where the sheet is drawn apart
    double bends { 0.42 }; ///< octaves up or down, where it turns
    double open { 0.16 }; ///< from here on a vowel is held
    double tight { -0.16 }; ///< and from here on a syllable is said again
    double back { 0.62 }; ///< where it turns more than this, it is said backwards
    double keeps { 5.5 }; ///< how much longer a vowel is held, the more it opens
} folded;

/** @brief Their voices, where the sheet has taken each, and what it is like there. */
struct Readers {
    struct Place {
        std::atomic<double> x {}, y {}, opens {}, turns {};
        double side {}, away {}, dull {};
    };
    struct Seen {
        std::atomic<float> loud {}, pitch { 200.0F }, hiss {};
    };

    std::array<Throat, circle.count> throats;
    std::array<Place, circle.count> places;
    std::array<Seen, circle.count> seen;
    std::array<std::atomic<bool>, circle.count> reads {};
    std::atomic<bool> held { false }; ///< whoever is on a vowel stays on it
    std::atomic<int> moved {}; ///< how often the low note has moved

    void takes(const Words& words)
    {
        for (auto& throat : throats) {
            throat = {};
            throat.voice = words.voice;
            throat.rate = words.rate;
        }
    }

    /** @brief Asks the sheet where everybody is by now. */
    void stand_on(const Sheet& sheet)
    {
        for (int who = 0; who < circle.count; ++who) {
            const auto fold = sheet.at(circle.all[who].home);
            const auto at = circle.all[who].home + fold.moved;
            places[who].x = at.x;
            places[who].y = at.y;
            places[who].opens = std::tanh(1.1 * fold.opens);
            places[who].turns = std::tanh(0.8 * fold.turns);
        }
    }

    /** @brief One block for each ear. */
    void speak(std::span<double> left, std::vector<double>& right)
    {
        right.assign(left.size(), 0.0);
        std::ranges::fill(left, 0.0);
        for (int who = 0; who < circle.count; ++who) {
            auto& place = places[who];
            auto& throat = throats[who];
            const double step = 1.0 / throat.rate;
            const double to = std::clamp(place.x / 1.6, -1.0, 1.0);
            const double far = Kinesis::map_clamped(place.y.load(), -0.8, 0.9, 0.0, 0.6);
            double sum = 0.0, rough = 0.0, last = 0.0;
            for (size_t n = 0; n < left.size(); ++n) {
                const double sample = throat.sample();
                place.side = Kinesis::damp(place.side, to, 0.05, step);
                place.away = Kinesis::damp(place.away, far, 0.05, step);
                // What is higher up is further away: softer, and the high does not get as far.
                place.dull += (sample - place.dull) * std::lerp(0.95, 0.14, place.away);
                const double heard = 0.8 * place.dull * (1.0 - 0.6 * place.away);
                const double side = 0.5 + 0.46 * place.side;
                left[n] += heard * std::sqrt(1.0 - side);
                right[n] += heard * std::sqrt(side);
                sum += sample * sample;
                rough += (sample - last) * (sample - last);
                last = sample;
            }
            seen[who].loud = std::sqrt(sum / left.size());
            seen[who].hiss = std::min(rough / (sum + 1e-6), 1.0);
            seen[who].pitch = throat.height() > 0.0 ? throat.height() : 200.0;
        }
    }
};

/** @brief Whoever holds it is reading, and stops when it goes. */
struct Turn {
    Readers* of {};
    int who {};

    Turn(Readers& readers, int which)
        : of(&readers)
        , who(which)
    {
        of->reads[who] = true;
    }
    Turn(Turn&& other) noexcept
        : of(std::exchange(other.of, nullptr))
        , who(other.who)
    {
    }
    Turn(const Turn&) = delete;
    Turn& operator=(const Turn&) = delete;
    Turn& operator=(Turn&&) = delete;
    ~Turn()
    {
        if (of) {
            of->throats[who].say({}); // in the middle of a word or not
            of->reads[who] = false;
        }
    }
};

inline Kriya::SampleDelay wait(double seconds)
{
    return Kriya::SampleDelay { seconds_to_samples(seconds) };
}

/**
 * @brief Somebody reads some phrases, as well as the sheet lets them.
 *
 * Where it is flat it is reading. Where it is drawn apart they cannot leave a vowel, where it is
 * pushed together they say things again, and where it turns their voice turns with it. All of it
 * is asked for again at every syllable, and while a vowel is held.
 */
inline Vruta::SoundRoutine reads(Turn given, const Words& words, int phrase, int many)
{
    co_await Kriya::GetAudioPromise {};
    const Turn turn = std::move(given);
    Readers& with = *turn.of;
    const int me = turn.who;
    const Reader& own = circle.all[me];
    Throat& throat = with.throats[me];
    const auto& place = with.places[me];
    const int all = std::ssize(words.phrases);
    const double spoken = words.all.front().pitch;
    const double low = spoken / std::max(std::round(spoken / circle.low), 1.0);
    const auto bend = [&place] { return std::exp2(folded.bends * place.turns); };

    for (int p = phrase; p < phrase + many; ++p) {
        const auto [first, last] = words.phrases[p % all];
        for (int s = first; s <= last; ++s) {
            const auto& is = words.all[s];
            const double opens = place.opens;
            const double whole = words.seconds(is.from, is.to);

            if (opens < folded.tight) { // no room: again, shorter and quicker each time
                const int often = 2 + std::floor(-4.0 * opens);
                for (int time = 0; time < often; ++time) {
                    const double part = whole * std::pow(0.68, time);
                    const double speed = own.speed * bend() * (1.0 + 0.10 * time);
                    throat.say({ .from = is.from, .to = is.from + words.samples(part),
                        .speed = speed, .loud = 0.9,
                        .backwards = std::abs(place.turns) > folded.back });
                    co_await wait(std::max(part / speed, 0.06));
                }
                continue;
            }
            if (opens < folded.open && !with.held) { // as it was said, dragged and bent a little
                const double speed = own.speed * std::exp2(-folded.drags * std::max(opens, 0.0));
                throat.say({ .from = is.from, .to = is.to, .speed = speed, .bends = bend(),
                    .backwards = std::abs(place.turns) > folded.back });
                co_await wait(whole / (speed * std::sqrt(bend())));
                continue;
            }

            // Too much room: they stay on the vowel, and what they sing draws the sheet further.
            const size_t head = words.head(is, 0.15);
            throat.say({ .from = head, .to = is.opens + words.samples(0.025), .speed = own.speed });
            co_await wait(words.seconds(head, is.opens) / own.speed);
            const double note = low * circle.moves[with.moved % circle.moves.size()]
                * own.partials[(s + p) % own.partials.size()];
            double stays = 0.12 + 0.9 * words.seconds(is.opens, is.closes);
            while (stays > 0.0 || with.held) {
                throat.hold(is, note * bend(), 0.14);
                co_await wait(0.02);
                stays -= 0.02 / (1.0 + folded.keeps * std::max(place.opens.load(), 0.0));
            }
            throat.say({ .from = is.closes - words.samples(0.02), .to = is.to,
                .speed = own.speed });
            co_await wait(std::min(words.seconds(is.closes, is.to), 0.1) / own.speed);
        }
        co_await wait(0.35 * (1.0 + 2.0 * std::max(place.opens.load(), 0.0)));
    }
    co_await wait(0.1);
}
