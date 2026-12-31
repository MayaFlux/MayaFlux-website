#pragma once

#include "bronze.hpp"

/** @brief The line everybody knows. Each four go to their last, and all of them to the gong. */
constexpr std::array<int, 16> balungan { 1, 0, 1, -1, 1, 0, 1, 2, 3, 2, 1, 0, 2, 1, 0, -1 };

/** @brief The pace, which is held by somebody and is not counted. */
struct Lead {
    double place {}; ///< in notes of the line, since the beginning
    double wants { 0.33 }; ///< seconds from one note of the line to the next
    double takes { 0.33 }; ///< seconds it takes now
    int fills { 1 }; ///< how many the quick player finds room for, to each note
    bool over {};

    void moment(double seconds)
    {
        takes = Kinesis::damp(takes, wants, 0.8, seconds);
        const double before = place;
        place += seconds / takes;
        // Room is found or given up only where two notes of the line begin.
        if (std::floor(place / 2.0) != std::floor(before / 2.0)) {
            const double gap = takes / fills;
            fills = gap > 0.36 ? std::min(2 * fills, 16) : fills;
            fills = gap < 0.155 ? std::max(fills / 2, 1) : fills;
        }
    }

    [[nodiscard]] int note(int at) const { return balungan[((at - 1) % 16 + 16) % 16]; }
};

/** @brief All of the instruments, and two ears. */
struct Gamelan {
    Lead lead;
    Metal metal;
    Set set;

    Instrument slenthem { set,
        { .of = metal.bar, .octave = -1, .seconds = 4.2, .loud = 0.062, .side = 0.1 } };
    Instrument demung { set,
        { .of = metal.bar, .seconds = 2.6, .loud = 0.080, .side = -0.35 } };
    Instrument saron { set,
        { .of = metal.bar, .octave = 1, .seconds = 1.9, .loud = 0.050, .side = 0.35 } };
    Instrument peking { set,
        { .of = metal.bar, .octave = 2, .seconds = 0.9, .loud = 0.029, .side = 0.6 } };
    Instrument bonang { set,
        { .of = metal.pot, .octave = 1, .seconds = 1.0, .loud = 0.036, .side = -0.6 } };
    Instrument kenong { set,
        { .of = metal.pot, .seconds = 3.0, .loud = 0.075, .side = -0.25 } };
    Instrument kempul { set,
        { .of = metal.gong, .octave = -1, .seconds = 3.0, .loud = 0.046, .side = 0.4 } };
    Instrument kethuk { set,
        { .of = metal.pot, .lowest = 1, .count = 1, .seconds = 0.14, .loud = 0.060, .side = 0.2 } };
    Instrument gong { set,
        { .of = metal.gong, .count = 1, .octave = -2, .seconds = 8.0, .loud = 0.095 } };

    std::array<Instrument*, 9> all {
        &slenthem, &demung, &saron, &peking, &bonang, &kenong, &kempul, &kethuk, &gong
    };
    std::array<std::vector<double>, 2> ears;

    explicit Gamelan(Set tuned)
        : set(tuned)
    {
    }

    void tune(const Set& to)
    {
        for (auto* instrument : all) {
            instrument->tune(to);
        }
    }

    /** @brief Everything that rings, from where it stands. */
    void hear(uint32_t samples)
    {
        for (auto& ear : ears) {
            ear.assign(samples, 0.0);
        }
        for (auto* instrument : all) {
            const double side = 0.42 * instrument->made.side;
            const std::array near { std::sqrt(0.5 - side), std::sqrt(0.5 + side) };
            for (auto& key : instrument->keys) {
                key->process_batch(samples);
                const auto rings = key->get_audio_buffer();
                for (size_t ear = 0; rings && ear < ears.size(); ++ear) {
                    for (uint32_t i = 0; i < samples; ++i) {
                        ears[ear][i] += near[ear] * (*rings)[i];
                    }
                }
            }
        }
        for (auto& ear : ears) {
            for (auto& sample : ear) {
                sample = Kinesis::soft_limit(sample, 0.7, 0.95);
            }
        }
    }
};
