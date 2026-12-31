#pragma once

#include "tuning.hpp"

using Nodes::Network::ModalNetwork;

/** @brief What is inside each kind of metal when it is struck, as multiples of its lowest tone. */
struct Metal {
    std::vector<double> bar { 1.0, 2.34, 2.76, 4.75, 5.08, 5.91 }; ///< measured on a saron
    std::vector<double> pot { 1.0, 1.52, 3.46, 3.92 }; ///< measured on a bonang
    std::vector<double> gong { 1.0, 1.013, 1.48, 2.0, 2.021, 2.67, 3.02 }; ///< by ear
};

/** @brief How an instrument is made, and where it stands. */
struct Made {
    std::vector<double> of;
    int lowest { -1 }; ///< the tone of its first key
    int count { 6 };
    double octave {};
    double seconds {}; ///< how long it rings
    double loud {};
    double side {}; ///< -1 left, 1 right
};

/** @brief One instrument, all of its keys, and the two hands on it. */
struct Instrument {
    Made made;
    std::vector<std::shared_ptr<ModalNetwork>> keys;
    std::optional<size_t> last;
    std::array<std::atomic<float>, 6> shines {}; ///< how hard each was struck, until it is seen

    Instrument(const Set& set, Made how)
        : made(std::move(how))
    {
        for (int i = 0; i < made.count; ++i) {
            const double stray = get_uniform_random(-3.0, 3.0) / 1200.0; // no two files agree
            const double pitch = hertz(set, made.lowest + i) * std::exp2(made.octave + stray);
            auto key = vega.ModalNetwork(made.of, pitch, made.seconds);
            for (size_t m = 0; m < made.of.size(); ++m) { // the high ones are gone first
                key->set_mode_decay_time(m, made.seconds / std::pow(made.of[m], 1.7));
            }
            keys.push_back(key);
        }
    }

    /** @brief Tunes it to another set, while it rings. */
    void tune(const Set& set)
    {
        for (int tone = made.lowest; auto& key : keys) {
            key->set({ .frequency = hertz(set, tone++) * std::exp2(made.octave) });
        }
    }

    /** @brief Strikes a key. */
    void hit(size_t key, double strength)
    {
        keys[key]->set({ .decay = 1.0 });
        keys[key]->excite(made.loud * strength);
        shines[key] = strength;
        last = key;
    }

    /** @brief Plays a tone, and with the other hand stops the one before. */
    void strike(int tone, double strength, bool stops = true)
    {
        const size_t key = tone - made.lowest;
        if (tone < made.lowest || key >= keys.size()) {
            return;
        }
        if (stops && last && *last != key) {
            keys[*last]->set({ .decay = 0.05 });
        }
        hit(key, strength);
    }
};
