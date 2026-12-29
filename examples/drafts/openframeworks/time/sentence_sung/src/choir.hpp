#pragma once

#include "throat.hpp"

/** @brief Who is there, and the room they are in. */
constexpr struct {
    int singers { 5 };
    double walks { 0.16 }; ///< seconds to get to another place
    double leaves { 0.4 }; ///< seconds to get further away
    double width { 0.46 }; ///< how far to the side a voice can be
    double far { 0.62 }; ///< how much is lost at the end of the room
    double loud { 0.85 };
} room;

/** @brief Five of the same person. They share a voice, a chord and nothing else. */
struct Choir {
    /** @brief What somebody is doing, for whoever wants to look. */
    struct Seen {
        std::atomic<float> loud {}, pitch { 100.0F }, sure {}, hiss {};
    };

    /** @brief Where somebody is. They walk there, and are heard on the way. */
    struct Place {
        std::atomic<double> to {}, far {}; ///< -1 left, 1 right, and 1 is the end of a long room
        double x {}, away {}, dull {};
    };

    std::array<Throat, room.singers> five;
    std::array<int, room.singers> at {}; ///< how far each has got, so that they can wait
    std::array<Seen, room.singers> seen;
    std::array<Place, room.singers> places;
    std::atomic<bool> held { false }; ///< by the hand: whoever is on a vowel stays on it
    std::atomic<double> opens { 0.0 }; ///< the hand spreads the chord, or closes it

    void takes(const Words& words)
    {
        for (auto& throat : five) {
            throat = {};
            throat.voice = words.voice;
            throat.rate = words.rate;
        }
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

    void goes(int who, double to, double far)
    {
        places[who].to = to;
        places[who].far = far;
    }

    /** @brief One block for each ear. */
    void sing(std::span<double> left, std::vector<double>& right)
    {
        right.assign(left.size(), 0.0);
        std::ranges::fill(left, 0.0);
        for (int who = 0; who < room.singers; ++who) {
            auto& place = places[who];
            const double step = 1.0 / five[who].rate;
            for (size_t n = 0; n < left.size(); ++n) {
                const double sample = five[who].sample();
                place.x = Kinesis::damp(place.x, place.to.load(), room.walks, step);
                place.away = Kinesis::damp(place.away, place.far.load(), room.leaves, step);
                // Far is softer, and the high does not get as far as the low.
                place.dull += (sample - place.dull) * std::lerp(0.95, 0.10, place.away);
                const double heard = room.loud * place.dull * (1.0 - room.far * place.away);
                const double side = 0.5 + room.width * std::clamp(place.x, -1.0, 1.0);
                left[n] += heard * std::sqrt(1.0 - side);
                right[n] += heard * std::sqrt(side);
                lately[who][(now + n) % lately[who].size()] = sample;
            }
            look(who, now + left.size());
        }
        now += left.size();
    }

private:
    /** @brief Hears what somebody really sang, and not what they were asked to. */
    void look(int who, size_t until)
    {
        const auto& all = lately[who];
        std::array<double, 480> near {};
        const size_t length = speech.skips * near.size();
        double sum = 0.0, rough = 0.0, last = 0.0;
        for (size_t i = 0; i < length; ++i) {
            const double sample = all[(until + all.size() - length + i) % all.size()];
            sum += sample * sample;
            rough += (sample - last) * (sample - last);
            last = sample;
            if (i % speech.skips == 0) {
                near[i / speech.skips] = sample;
            }
        }
        auto& own = seen[who];
        own.loud = std::sqrt(sum / length);
        own.hiss = std::min(rough / (sum + 1e-6), 1.0);
        const auto turn = Kinesis::estimate_period(
            near, speech.skips / five[who].rate, 1.0 / 700.0, 1.0 / speech.lowest);
        const bool sings = own.loud > speech.faint;
        own.sure = sings ? turn.strength : 0.0;
        if (sings && turn.strength > speech.sure) {
            own.pitch = 1.0 / turn.period;
        }
    }

    std::array<std::array<double, 4096>, room.singers> lately {};
    size_t now {};
};
