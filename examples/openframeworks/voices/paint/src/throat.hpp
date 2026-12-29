#pragma once

#include "syllables.hpp"

/** @brief How somebody sings. Times are in seconds. */
constexpr struct {
    double opens { 0.09 }; ///< until a held vowel is there
    double closes { 0.16 };
    double begins { 0.004 }; ///< of a spoken piece, so that a cut is not a click
    double ends { 0.012 };
    double gives_way { 0.006 }; ///< to the next piece
    double sways { 5.1 }; ///< times a second
    double sway { 0.0045 };
    double strays { 0.0005 }; ///< from the pitch, a little more with each turn
    double wanders { 1.4 }; ///< turns of the vowel, forwards or back, so that it never loops
} singing;

/**
 * @brief Somebody who can say any part of a recording, and stay on any vowel of it as long as they
 * like and as high as they like.
 *
 * A vowel is held by saying its turns again, one after the other. How often they come is the pitch,
 * and what each of them looks like is the mouth. So the pitch moves and the person stays the same.
 * Discrete::pitch_synchronous_overlap_add does this to a whole recording at once. Here nobody knows
 * yet how long it will be.
 */
struct Throat {
    std::span<const double> voice;
    double rate { 48000.0 };

    /** @brief A piece of the recording. Below a speed of one it is slower and lower. */
    struct Piece {
        size_t from {}, to {};
        double speed { 1.0 };
        double bends { 1.0 }; ///< the speed by the end of it, as a multiple
        double loud { 1.0 };
        bool backwards {};
    };

    void say(const Piece& piece)
    {
        before = now;
        before.left = std::min(before.left, singing.gives_way * rate);
        now = { .piece = piece, .length = 1.0 * std::max(piece.to, piece.from) - piece.from };
        now.left = now.length / piece.speed;
        holds = false;
    }

    /** @brief Stays on a vowel, and slides to another height. */
    void hold(const Syllable& on, double height, double slides = 0.5)
    {
        if (!holds || vowel != &on) {
            pitch = pitch > 0.0 && holds ? pitch : on.pitch;
            vowel = &on;
            where = 0.35 * on.turns.size();
            next = 0.0;
        }
        holds = true;
        wants = height;
        slide = slides;
    }

    void lets_go() { holds = false; }
    [[nodiscard]] double height() const { return pitch; }
    [[nodiscard]] bool busy() const { return now.at < now.length || holds; }

    double sample()
    {
        open = Kinesis::damp_asymmetric(
            open, holds ? 1.0 : 0.0, singing.opens, singing.closes, 1.0 / rate);
        const double spoken = read(now) + read(before);
        return vowel && open > 1e-4 ? spoken + open * sung() : spoken;
    }

private:
    struct Saying {
        Piece piece;
        double length {}, at {}, left {}; ///< samples
    };
    struct Turn {
        size_t middle {};
        double at { 1.0 }, wide {}; ///< samples since it began, and half of what it takes
    };

    double read(Saying& now)
    {
        if (now.at >= now.length || now.left <= 0.0) {
            return 0.0;
        }
        const auto& piece = now.piece;
        const double place = piece.from + (piece.backwards ? now.length - 1.0 - now.at : now.at);
        const size_t whole = place;
        const size_t beside = std::min(whole + 1, voice.size() - 1);
        const double soft = std::min({ 1.0, now.at / (singing.begins * rate),
            (now.length - now.at) / (singing.ends * rate), now.left / (singing.gives_way * rate) });
        now.at += piece.speed * std::pow(piece.bends, now.at / now.length);
        now.left -= piece.bends == 1.0 ? 1.0 : 0.0;
        return piece.loud * soft * std::lerp(voice[whole], voice[beside], place - whole);
    }

    double sung()
    {
        pitch = Kinesis::damp(pitch, wants, slide, 1.0 / rate);
        sways += singing.sways / rate;
        const double sway = singing.sway * std::sin(2.0 * std::numbers::pi * sways);
        if (--next <= 0.0) {
            next += rate / (pitch * (1.0 + sway + strays));
            strays = 0.97 * strays + get_uniform_random(-singing.strays, singing.strays);
            const double last = vowel->turns.size() - 1.0;
            where += get_uniform_random(-singing.wanders, singing.wanders);
            where = std::clamp(where, 0.2 * last, 0.75 * last);
            const size_t which = where;
            newest = (newest + 1) % turns.size();
            turns[newest] = { vowel->turns[which], 0.0, rate / vowel->pitch };
        }

        double out = 0.0;
        for (auto& turn : turns) {
            if (turn.at < 2.0 * turn.wide) {
                const size_t place = turn.middle + turn.at - std::floor(turn.wide);
                const double soft = 0.5 - 0.5 * std::cos(std::numbers::pi * turn.at / turn.wide);
                out += place < voice.size() ? soft * voice[place] : 0.0;
                turn.at += 1.0;
            }
        }
        return out;
    }

    Saying now, before;
    std::array<Turn, 12> turns; ///< as many as can overlap
    size_t newest {};
    const Syllable* vowel {};
    bool holds {};
    double pitch {}, wants {}, slide { 0.5 }, open {};
    double where {}, next {}, sways {}, strays {};
};

inline Kriya::SampleDelay wait(double seconds)
{
    return Kriya::SampleDelay { seconds_to_samples(seconds) };
}
