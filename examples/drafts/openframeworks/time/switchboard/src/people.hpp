#pragma once

#include "throat.hpp"

/** @brief Somebody in the room, all of them made of the same voice. */
struct Person {
    glm::vec2 home; ///< in the picture and in the sound, up to 1 above and 1.78 to the side
    float size; ///< of their cloth
    double far; ///< 1 is the end of a long room
    double speed; ///< of what they say, so that some are larger and some are smaller
    int patience; ///< how often they let it ring
    std::array<double, 3> partials; ///< of one low note, which is never sung itself
};

/** @brief The five of them, and nobody in the middle. */
constexpr struct {
    int count { 5 };
    int last { 4 }; ///< the one who does not answer
    std::array<Person, 5> all { {
        { { -1.12F, 0.30F }, 0.56F, 0.05, 1.0, 1, { 4, 5, 6 } },
        { { -0.42F, -0.52F }, 0.46F, 0.15, 0.86, 2, { 3, 4, 5 } },
        { { 0.34F, 0.46F }, 0.40F, 0.35, 1.13, 1, { 6, 7, 8 } },
        { { 1.06F, -0.40F }, 0.52F, 0.10, 0.94, 2, { 5, 6, 7 } },
        { { 1.44F, 0.62F }, 0.27F, 0.70, 0.76, 99, { 3, 4, 9 } },
    } };
    double walks { 0.35 }; ///< seconds to get nearer to somebody
    double loud { 0.9 };
} room;

/** @brief Their voices, and where each is heard. */
struct People {
    /** @brief What somebody is doing, for whoever wants to look. */
    struct Seen {
        std::atomic<float> loud {}, pitch { 100.0F }, hiss {};
    };

    /** @brief Where a voice is, and how much it holds itself back. */
    struct Place {
        std::atomic<double> to {}, far {}, soft { 1.0 };
        double x {}, away {}, level { 1.0 }, dull {};
    };

    std::array<Throat, room.count> voices;
    std::array<Place, room.count> places;
    std::array<Seen, room.count> seen;

    People()
    {
        for (int who = 0; who < room.count; ++who) {
            goes_home(who);
            places[who].x = places[who].to;
            places[who].away = places[who].far;
        }
    }

    void takes(const Words& words)
    {
        for (auto& throat : voices) {
            throat = {};
            throat.voice = words.voice;
            throat.rate = words.rate;
        }
    }

    void goes_home(int who)
    {
        places[who].to = room.all[who].home.x / 1.5;
        places[who].far = room.all[who].far;
        places[who].soft = 1.0;
    }

    /** @brief Turns to somebody and comes nearer, the more so the longer they have talked. */
    void turns_to(int who, int whom, double warm)
    {
        const double own = room.all[who].home.x / 1.5, theirs = room.all[whom].home.x / 1.5;
        places[who].to = std::lerp(own, theirs, 0.3 * warm);
        places[who].far = room.all[who].far * (1.0 - 0.7 * warm);
    }

    /** @brief One block for each ear. */
    void speak(std::span<double> left, std::vector<double>& right)
    {
        right.assign(left.size(), 0.0);
        std::ranges::fill(left, 0.0);
        for (int who = 0; who < room.count; ++who) {
            auto& place = places[who];
            auto& throat = voices[who];
            const double step = 1.0 / throat.rate;
            double sum = 0.0, rough = 0.0, last = 0.0;
            for (size_t n = 0; n < left.size(); ++n) {
                const double sample = throat.sample();
                place.x = Kinesis::damp(place.x, place.to.load(), room.walks, step);
                place.away = Kinesis::damp(place.away, place.far.load(), room.walks, step);
                place.level = Kinesis::damp(place.level, place.soft.load(), 0.08, step);
                // Far is softer, and the high does not get as far as the low.
                place.dull += (sample - place.dull) * std::lerp(0.95, 0.12, place.away);
                const double nears = 1.0 - 0.6 * place.away;
                const double heard = room.loud * place.level * place.dull * nears;
                const double side = 0.5 + 0.46 * std::clamp(place.x, -1.0, 1.0);
                left[n] += heard * std::sqrt(1.0 - side);
                right[n] += heard * std::sqrt(side);
                sum += sample * sample;
                rough += (sample - last) * (sample - last);
                last = sample;
            }
            seen[who].loud = std::sqrt(sum / left.size()) * place.level;
            seen[who].hiss = std::min(rough / (sum + 1e-6), 1.0);
            seen[who].pitch = throat.height();
        }
    }
};
