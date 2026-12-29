#pragma once

#include "MayaFlux/MayaFlux.hpp"

#include "MayaFlux/Kinesis/Discrete/Analysis.hpp"
#include "MayaFlux/Kinesis/Discrete/Extract.hpp"
#include "MayaFlux/Kinesis/Discrete/IntervalScan.hpp"
#include "MayaFlux/Kinesis/Discrete/Transform.hpp"
#include "MayaFlux/Kinesis/TemporalMeasures.hpp"

using namespace MayaFlux;
namespace Discrete = Kinesis::Discrete;

/** @brief What counts as a vowel when somebody talks. */
constexpr struct {
    double lowest { 75.0 }; ///< that a voice is looked for, in turns a second
    double highest { 420.0 };
    double sure { 0.5 }; ///< how well it repeats itself, up to 1
    double loud { 0.02 };
    double faint { 0.004 }; ///< below this nothing is said
    double shortest { 0.065 }; ///< seconds
    double leap { 0.3 }; ///< octaves from one moment to the next that make it another vowel
    double pause { 0.34 }; ///< seconds of silence that end a phrase
    int breath { 10 }; ///< syllables in a phrase at most
    size_t skips { 4 }; ///< the repeating is found well enough on every fourth sample
} speech;

/** @brief A piece of speech: what comes before the vowel, the vowel, and what comes after it. */
struct Syllable {
    size_t from {}, opens {}, closes {}, to {}; ///< samples
    double pitch {}; ///< of the vowel, in turns a second
    std::vector<size_t> turns; ///< where each turn of the vowel is at its strongest
    bool last {}; ///< of a phrase, since a silence comes after it
};

/** @brief Where each turn of a vowel is at its strongest, each looked for near the one before. */
inline std::vector<size_t> turns_of(
    std::span<const double> voice, const Syllable& vowel, double rate)
{
    const size_t turn = rate / vowel.pitch;
    const auto strongest = [voice](size_t from, size_t to) {
        const auto near = voice.subspan(from, std::min(to, voice.size()) - from);
        return from + std::ranges::distance(near.begin(), std::ranges::max_element(near));
    };
    std::vector<size_t> turns;
    size_t at = strongest(vowel.opens, vowel.opens + turn);
    while (at + turn < vowel.closes) {
        turns.push_back(at);
        at = strongest(at + turn - turn / 6, at + turn + turn / 6);
    }
    return turns;
}

/**
 * @brief Finds the syllables in a recording of somebody talking.
 *
 * A vowel is where the sound repeats itself, and how soon it repeats is how high it is spoken.
 */
inline std::vector<Syllable> syllables(std::span<const double> voice, double rate)
{
    const uint32_t hop = rate / 100.0, window = rate / 24.0;
    const size_t moments = Discrete::num_windows(voice.size(), window, hop);
    const auto loud = Discrete::rms(voice, moments, hop, window);

    std::vector<double> pitch(moments), sure(moments), near(window / speech.skips);
    std::vector<size_t> places(moments);
    for (size_t m = 0; m < moments; ++m) {
        for (size_t i = 0; i < near.size(); ++i) {
            near[i] = voice[m * hop + speech.skips * i];
        }
        const auto turn = Kinesis::estimate_period(
            near, speech.skips / rate, 1.0 / speech.highest, 1.0 / speech.lowest);
        places[m] = m * hop + window / 4;
        pitch[m] = turn.period > 0.0 ? 1.0 / turn.period : 0.0;
        sure[m] = turn.strength;
    }
    const auto leaps = [&pitch](size_t m) {
        return pitch[m] > 0.0 && pitch[m - 1] > 0.0
            && std::abs(std::log2(pitch[m] / pitch[m - 1])) > speech.leap;
    };

    // A leap ends one vowel and begins another, so what lies between two is scanned by itself.
    const uint32_t shortest = speech.shortest * rate;
    std::vector<std::pair<size_t, size_t>> vowels;
    for (size_t m = 0; m < moments;) {
        size_t end = m + 1;
        while (end < moments && !leaps(end)) {
            ++end;
        }
        const uint32_t first = places[m];
        Discrete::IntervalScanner scanner({ .enter = speech.sure, .leave = speech.sure,
            .gate_threshold = speech.loud, .hop = hop, .first_sample = first,
            .min_run = shortest, .min_gap = 0, .padding = 0 });
        const auto gate = std::span(loud).subspan(m, end - m);
        vowels.append_range(scanner.push(std::span(sure).subspan(m, end - m), gate));
        vowels.append_range(scanner.flush());
        m = end;
    }
    const auto heights = Discrete::interval_median(pitch, places, vowels);

    std::vector<Syllable> found;
    for (size_t v = 0; v < vowels.size(); ++v) {
        const auto [opens, closes] = vowels[v];
        const size_t before = v == 0 ? 0 : vowels[v - 1].second;
        const size_t after = v + 1 == vowels.size() ? voice.size() : vowels[v + 1].first;

        // The consonants belong to the nearer vowel.
        size_t from = opens / hop, to = closes / hop;
        while (from * hop > before + (opens - before) / 3 && loud[from] > speech.faint) {
            --from;
        }
        const size_t halfway = after - (after - closes) / 2;
        while (to * hop < halfway && to + 1 < moments && loud[to] > speech.faint) {
            ++to;
        }
        Syllable own { .from = std::max(from * hop, before), .opens = opens, .closes = closes,
            .to = std::clamp(to * hop, closes, after), .pitch = heights[v],
            .last = after - closes > speech.pause * rate };
        own.turns = turns_of(voice, own, rate);
        if (own.turns.size() > 4) {
            found.push_back(std::move(own));
        }
    }
    return found;
}

/** @brief The first channel of a recording, as loud as any other. */
inline std::vector<double> voice_of(const Kakshya::SoundStreamContainer& recording)
{
    const size_t length = recording.get_num_frames();
    if (length == 0) {
        return {};
    }
    const auto first = Kakshya::Region::audio_span(0, length - 1, 0, 0);
    auto voice = std::get<std::vector<double>>(recording.get_region_data(first).front());
    const double most = Discrete::peak(voice, 1, length, length).front();
    Discrete::linear(voice, 0.7 / std::max(most, 0.02), 0.0);
    return voice;
}

/** @brief The note about as low as this that a spoken pitch is a partial of. */
inline double low_note(double spoken, double about)
{
    return spoken / std::max(std::round(spoken / about), 1.0);
}

/** @brief A recording, and what was found in it. */
struct Words {
    std::vector<double> voice;
    double rate { 48000.0 };
    std::vector<Syllable> all;
    std::vector<std::pair<int, int>> phrases; ///< first and last syllable of each

    Words(std::vector<double> said, double at_rate)
        : voice(std::move(said))
        , rate(at_rate)
        , all(syllables(voice, rate))
    {
        for (int i = 0, from = 0; i < std::ssize(all); ++i) {
            if (all[i].last || i - from + 1 == speech.breath || i + 1 == std::ssize(all)) {
                phrases.emplace_back(from, i);
                from = i + 1;
            }
        }
    }

    [[nodiscard]] size_t samples(double seconds) const { return seconds * rate; }
    [[nodiscard]] double seconds(size_t from, size_t to) const { return (to - from) / rate; }

    /** @brief Where to begin a syllable, to have its vowel within this many seconds. */
    [[nodiscard]] size_t head(const Syllable& own, double longest) const
    {
        return own.opens - std::min(own.opens - own.from, samples(longest));
    }
};
