#pragma once

#include "MayaFlux/MayaFlux.hpp"

/**
 * @brief Which tones a raga rises by, and which it falls by. Counted from home, 0 to 11.
 *
 * This is the least that can be written down about a raga. What it leans on, how it turns and what
 * it avoids are not here. Correct these, or put your own beside them.
 */
struct Raga {
    std::string name;
    glm::vec3 color;
    std::vector<int> up, down;
};

const std::vector<Raga> ragas {
    { "Bhimpalasi", { 0.95F, 0.46F, 0.4F }, { 0, 3, 5, 7, 10 }, { 0, 2, 3, 5, 7, 9, 10 } },
    { "Bhupali", { 0.95F, 0.72F, 0.26F }, { 0, 2, 4, 7, 9 }, { 0, 2, 4, 7, 9 } },
    { "Malkauns", { 0.42F, 0.56F, 1.0F }, { 0, 3, 5, 8, 10 }, { 0, 3, 5, 8, 10 } },
    { "Yaman", { 0.45F, 0.85F, 0.6F }, { 0, 2, 4, 6, 9, 11 }, { 0, 2, 4, 6, 7, 9, 11 } },
    { "Bhairav", { 0.95F, 0.4F, 0.72F }, { 0, 1, 4, 5, 7, 8, 11 }, { 0, 1, 4, 5, 7, 8, 11 } },
    { "Desh", { 0.4F, 0.82F, 0.9F }, { 0, 2, 5, 7, 11 }, { 0, 2, 4, 5, 7, 9, 10 } },
};

enum class Way { Up, Down, Either };

/** @brief How high a tone of the twelve is above home, in octaves. Another tuning goes here. */
double height(int tone, int octave)
{
    const std::array ratios { 1.0, 16.0 / 15, 9.0 / 8, 6.0 / 5, 5.0 / 4, 4.0 / 3, 45.0 / 32,
        3.0 / 2, 8.0 / 5, 5.0 / 3, 9.0 / 5, 15.0 / 8 };
    return octave + std::log2(ratios[tone]);
}

/** @brief Every pitch one raga has within reach, on the way up, down, or on either. */
std::vector<double> pitches(const Raga& raga, Way way)
{
    std::vector<double> found;
    for (int octave = -1; octave <= 1; ++octave) {
        for (int tone = 0; tone < 12; ++tone) {
            const bool rises = std::ranges::contains(raga.up, tone) && way != Way::Down;
            const bool falls = std::ranges::contains(raga.down, tone) && way != Way::Up;
            const double pitch = height(tone, octave);
            if ((rises || falls) && pitch > -0.45 && pitch < 1.05) {
                found.push_back(pitch);
            }
        }
    }
    return found;
}
