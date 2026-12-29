#pragma once

#include "air.hpp"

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
} room;

/** @brief Their voices, and where each is heard. */
struct People {
    /** @brief What somebody is doing, for whoever wants to look. */
    struct Seen {
        std::atomic<float> loud {}, pitch { 100.0F }, hiss {};
    };

    std::array<Throat, room.count> voices;
    std::array<Seen, room.count> seen;
    Air air { voices,
        { .walks = 0.35, .leaves = 0.35, .quietens = 0.08, .dull = 0.12, .loud = 0.9 } };

    People()
    {
        for (int who = 0; who < room.count; ++who) {
            goes_home(who);
            air.arrives(who);
        }
        air.hears = [this](int who, std::span<const double> voice) {
            seen[who].loud = air.loud[who] * air.places[who].soft;
            seen[who].hiss = hiss_of(voice);
            seen[who].pitch = voices[who].height();
        };
    }

    void goes_home(int who)
    {
        air.goes(who, room.all[who].home.x / 1.5, room.all[who].far);
        air.places[who].soft = 1.0;
    }

    /** @brief Turns to somebody and comes nearer, the more so the longer they have talked. */
    void turns_to(int who, int whom, double warm)
    {
        const double own = room.all[who].home.x / 1.5, theirs = room.all[whom].home.x / 1.5;
        air.goes(who, std::lerp(own, theirs, 0.3 * warm), room.all[who].far * (1.0 - 0.7 * warm));
    }
};
