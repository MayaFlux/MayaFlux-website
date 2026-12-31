#pragma once

#include "MayaFlux/MayaFlux.hpp"

/** @brief Five tones of one gamelan, and where the first comes back. In cents above the first. */
struct Set {
    std::string_view name;
    double first {}; ///< hertz
    std::array<double, 5> tones {};
    double again { 1200.0 };
};

/**
 * @brief Two that Jaap Kunst measured. No two sets are tuned alike, and none is the right one.
 *
 * How high the first tone of the second one stood is not in the source, and is a guess.
 */
constexpr std::array<Set, 2> sets { {
    { "Kyahi Kanyut Mesem, Mangkunegaran, Solo", 291.0, { 0.0, 223.0, 476.0, 712.0, 937.0 } },
    { "Madu Kentir, Jogjakarta", 270.0, { 0.0, 240.0, 482.0, 711.0, 931.0 }, 1199.0 },
} };

/** @brief A tone of the set, with 0 for the first, and below 0 or above 4 an octave further. */
double hertz(const Set& set, int tone)
{
    const int octave = tone >= 0 ? tone / 5 : (tone - 4) / 5;
    return set.first * std::exp2((set.tones[tone - 5 * octave] + octave * set.again) / 1200.0);
}
