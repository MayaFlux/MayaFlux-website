#pragma once

#include "people.hpp"

/** @brief How calls go. Times are in seconds. */
constexpr struct {
    int calls { 12 }; ///< at once
    int tries { 4 }; ///< before somebody gives up
    int rings { 4 }; ///< in one try
    int turns { 7 }; ///< until they have told each other everything
    double again { 0.8 }; ///< before the second try, and twice as long before each after it
    double shouts { 1.45 }; ///< who is further away than this has to be sung to
    double low { 54.0 }; ///< about how low the note is that everybody is tuned to
    std::array<double, 6> moves { 1.0, 8.0 / 9.0, 4.0 / 5.0, 1.0, 7.0 / 8.0, 6.0 / 5.0 };
} manners;

/** @brief Who is talking to whom, and how far they have got. */
struct Board {
    struct Call {
        std::atomic<bool> taken { false }, talking { false };
        std::atomic<int> tries {}, rings {};
        int from {}, to {}, reason {}; ///< calls made for one reason need only one answer
        int number {}; ///< no two calls have the same
    };

    People people;
    const Words* words {};
    std::array<Call, manners.calls> calls;
    std::array<std::atomic<int>, room.count> with {}; ///< the reason somebody is busy, or 0
    std::array<std::array<int, room.count>, room.count> stopped {}; ///< the word they were cut at
    std::atomic<int> reasons {}, numbers {}, answered {}, next {};
    std::atomic<bool> relents { false }; ///< whether the last of them answers after all

    std::function<void(int call)> connect;
    std::function<void(int call)> cut; ///< ends it wherever it has got to

    [[nodiscard]] int busy() const
    {
        return std::ranges::count_if(calls, [](auto& call) { return call.taken.load(); });
    }

    [[nodiscard]] bool patient(int who, int rings) const
    {
        return rings < (who == room.last && relents ? 2 : room.all[who].patience);
    }

    /** @brief Whether somebody has answered already, of all who were asked for one reason. */
    [[nodiscard]] bool settled(int reason) const
    {
        return std::ranges::any_of(calls, [reason](auto& call) {
            return call.taken && call.talking && call.reason == reason;
        });
    }

    /** @brief Keeps somebody for a reason, unless they are busy with another. */
    bool takes(int who, int reason)
    {
        int nobody = 0;
        return with[who].compare_exchange_strong(nobody, reason) || nobody == reason;
    }

    /** @brief Where these two were cut off, whoever of them calls. Below zero they were not. */
    int& left_at(int one, int other)
    {
        return stopped[std::min(one, other)][std::max(one, other)];
    }

    void forgets()
    {
        for (auto& row : stopped) {
            row.fill(-1);
        }
        next = 0;
    }

    [[nodiscard]] double height(int who, int turn) const
    {
        const double spoken = words->all.front().pitch;
        const double low = spoken / std::max(std::round(spoken / manners.low), 1.0);
        const double moved = low * manners.moves[answered % manners.moves.size()];
        return moved * room.all[who].partials[turn % 3];
    }
};

/**
 * @brief A place in a call. Whoever holds it is in the call, and when it goes, so do they.
 *
 * It goes when the call is over, and also when the call is cut, in the middle of a word or not.
 */
struct Seat {
    Board* on {};
    int call {};
    bool said_goodbye {};

    Seat(Board& board, int which)
        : on(&board)
        , call(which)
    {
    }
    Seat(Seat&& other) noexcept
        : on(std::exchange(other.on, nullptr))
        , call(other.call)
        , said_goodbye(other.said_goodbye)
    {
    }
    Seat(const Seat&) = delete;
    Seat& operator=(const Seat&) = delete;
    Seat& operator=(Seat&&) = delete;

    ~Seat()
    {
        if (on) {
            auto& mine = on->calls[call];
            mine.taken = false;
            leaves(mine.from);
            leaves(mine.to);
            mine.talking = false;
        }
    }

    void leaves(int who) const
    {
        const int reason = on->calls[call].reason;
        const bool still = std::ranges::any_of(on->calls, [who, reason](auto& other) {
            return other.taken && other.reason == reason && (other.from == who || other.to == who);
        });
        if (still || on->with[who] != reason) {
            return;
        }
        if (!said_goodbye) {
            on->people.voices[who].say({});
        }
        on->people.goes_home(who);
        on->with[who] = 0;
    }
};

inline Kriya::SampleDelay wait(double seconds)
{
    return Kriya::SampleDelay { seconds_to_samples(seconds) };
}

inline double about(double seconds) { return seconds * get_uniform_random(0.85, 1.2); }

/**
 * @brief One call, from the first word to the last.
 *
 * Somebody asks with the first half of a sentence and waits on its last vowel. Whoever answers
 * finishes the sentence. Nothing here says what happens when the call is cut. It can end at any
 * `co_await`, and then the seat goes like any other object, and takes both of them with it.
 */
inline Vruta::SoundRoutine talk(Seat given)
{
    co_await Kriya::GetAudioPromise {};
    Seat seat = std::move(given); // so that it is left with the last word
    Board& on = *seat.on;
    auto& mine = on.calls[seat.call];
    const Words& words = *on.words;
    const int from = mine.from, to = mine.to, all = std::ssize(words.all);
    const Person& asks = room.all[from];
    Throat& asking = on.people.voices[from];
    int& stopped = on.left_at(from, to);

    // They go on at the word where they were cut off, or somebody begins another sentence.
    const auto [first, last] = words.phrases[on.next++ % words.phrases.size()];
    int at = stopped >= 0 ? stopped % all : first;
    const int half = stopped >= 0 ? 1 : (last - first) / 2 + 1;
    bool answers = false;

    for (int tries = 0; tries < manners.tries && !answers; ++tries) {
        mine.tries = tries;
        mine.rings = 0;
        while (!on.takes(from, mine.reason)) { // they have been called themselves meanwhile
            co_await wait(0.02);
        }
        on.people.turns_to(from, to, 0.4);

        // Each time shorter, and in more of a hurry.
        const int asked = std::max(half - tries, 1);
        const auto& vowel = words.all[std::min(at + asked, all) - 1];
        const double speed = asks.speed * (1.0 + 0.08 * tries);
        asking.say({ .from = words.all[at].from, .to = vowel.closes, .speed = speed });
        co_await wait(words.seconds(words.all[at].from, vowel.opens) / speed + 0.05);

        // And waits on the last vowel, which sinks, because nobody can wait for ever.
        for (int ring = 0; ring < manners.rings && !answers; ++ring) {
            mine.rings = ring + 1;
            if (on.with[to] != 0 && on.with[to] != mine.reason) { // engaged
                for (int time = 0; time < 4; ++time) {
                    asking.say({ .from = words.head(vowel, 0.05),
                        .to = vowel.opens + words.samples(0.06), .speed = speed });
                    co_await wait(0.16);
                }
                break;
            }
            const double sinks = std::exp2(-0.09 * ring * (1.0 + tries));
            asking.hold(vowel, on.height(from, tries) * sinks, 0.3);
            on.people.places[from].soft = 0.8 / (1.0 + 0.35 * ring);
            co_await wait(about(0.62) / (1.0 + 0.15 * tries));
            answers = !on.patient(to, ring + 1) && !on.settled(mine.reason)
                && on.takes(to, mine.reason);
        }
        if (answers) {
            at += asked;
            break;
        }
        asking.lets_go();
        co_await wait(0.2);
        on.people.places[from].soft = 1.0;
        if (std::ranges::count_if(on.calls, [&mine](auto& other) {
                return other.taken && other.reason == mine.reason;
            })
            == 1) {
            on.with[from] = 0; // free for others while they wait
        }
        // Not everybody waits as long, or two who call each other would never meet.
        co_await wait(manners.again * std::pow(2.0, tries) * get_uniform_random(0.7, 1.3));
    }

    if (!answers) {
        while (!on.takes(from, mine.reason)) {
            co_await wait(0.02);
        }
        const auto& word = words.all[at];
        asking.say({ .from = word.from, .to = word.to, .speed = 0.8 * asks.speed, .bends = 0.4 });
        co_await wait(1.4);
        seat.said_goodbye = true;
        co_return;
    }

    // Whoever else was asked for the same reason is not needed any more.
    mine.talking = true;
    ++on.answered;
    for (int other = 0; other < manners.calls; ++other) {
        if (other != seat.call && on.calls[other].taken && on.calls[other].reason == mine.reason) {
            on.cut(other);
        }
    }

    const bool shouts = glm::distance(asks.home, room.all[to].home) > manners.shouts;
    const Syllable* kept = nullptr;
    for (int turn = 0; turn < manners.turns; ++turn) {
        const int who = turn % 2 == 0 ? to : from, other = turn % 2 == 0 ? from : to;
        Throat& says = on.people.voices[who];
        const double warm = (turn + 1.0) / manners.turns;
        const double speed = room.all[who].speed;
        on.people.turns_to(who, other, warm);
        on.people.turns_to(other, who, warm);
        on.people.places[who].soft = 1.0;
        on.people.places[other].soft = 0.3 + 0.25 * warm;

        // Whoever listens stays on their own last vowel, and comes into tune.
        if (kept) {
            on.people.voices[other].hold(*kept, on.height(other, turn), 0.5);
        }

        // At first a word or two, and then they hardly let each other finish.
        const int many = shouts ? 1 + turn / 2 : 2 + (turn * 2) % 5;
        for (int word = 0; word < many; ++word, ++at) {
            const auto& own = words.all[at % all];
            stopped = at % all;
            const size_t head = words.head(own, 0.16);
            kept = &own;
            if (!shouts) {
                says.say({ .from = own.from, .to = own.to, .speed = speed,
                    .bends = word + 1 == many ? 0.86 : 1.0 });
                co_await wait(words.seconds(own.from, own.to) / speed * (1.0 - 0.2 * warm));
                continue;
            }
            says.say({ .from = head, .to = own.opens + words.samples(0.025) });
            co_await wait(words.seconds(head, own.opens));
            says.hold(own, on.height(who, turn + word), 0.16);
            co_await wait(about(0.3 + 1.1 * words.seconds(own.opens, own.closes)));
        }
        co_await wait(about(0.22) * (1.0 - warm));
    }

    // In the end they are on one vowel, and leave it together.
    stopped = -1;
    const auto& end = words.all[(at - 1) % all];
    for (const int who : { from, to }) {
        on.people.places[who].soft = 0.8;
        on.people.voices[who].hold(end, on.height(who, who), 0.4);
    }
    co_await wait(about(1.9));
    for (const int who : { from, to }) {
        on.people.voices[who].say({ .from = end.closes - words.samples(0.02), .to = end.to });
    }
    co_await wait(0.35);
    seat.said_goodbye = true;
}

/** @brief Has somebody call somebody. Several calls can be made for the same reason. */
inline void dial(Board& on, int from, int to, int reason)
{
    const auto free = std::ranges::find_if(
        on.calls, [](auto& call) { return !call.taken.exchange(true); });
    if (free != on.calls.end()) {
        free->from = from;
        free->to = to;
        free->reason = reason;
        free->number = ++on.numbers;
        free->tries = free->rings = 0;
        free->talking = false;
        on.connect(std::ranges::distance(on.calls.begin(), free));
    }
}

inline void dial(Board& on, int from, int to) { dial(on, from, to, ++on.reasons); }

/** @brief The call between two people, whoever made it, or -1. */
inline int call_between(const Board& on, int one, int other)
{
    const auto found = std::ranges::find_if(on.calls, [one, other](auto& call) {
        return call.taken && std::minmax(call.from, call.to) == std::minmax(one, other);
    });
    return found == on.calls.end() ? -1 : std::ranges::distance(on.calls.begin(), found);
}

/** @brief One of them asks all the others at once. Whoever answers first is the one. */
inline void asks_all(Board& on, int from)
{
    const int reason = ++on.reasons;
    for (int to = 0; to < room.last; ++to) {
        if (to != from) {
            dial(on, from, to, reason);
        }
    }
}

/** @brief All of them want the same one. */
inline void all_ask(Board& on, int to)
{
    for (int from = 0; from < room.count; ++from) {
        if (from != to) {
            dial(on, from, to);
        }
    }
}

inline void cut_all(Board& on)
{
    for (int call = 0; call < manners.calls; ++call) {
        on.cut(call);
    }
}
