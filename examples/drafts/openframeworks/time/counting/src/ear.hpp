#pragma once

#include "count.hpp"

#include "MayaFlux/Kinesis/Covariation.hpp"
#include "MayaFlux/Kinesis/MotionChannel.hpp"

constexpr struct {
    double step = 1.0 / 60.0; ///< seconds from one moment to the next
    size_t remembers = 420; ///< moments it judges by, seven seconds
    int reach = 80; ///< moments one may be behind another
    int moments = 1024; ///< kept for the picture
} ear;

/**
 * @brief Finds out who has to do with whom, only by listening.
 *
 * It is never told which ties the voices have. It hears five levels, and looks for one that does
 * what another did a while before.
 */
struct Ear {
    using Model = Kinesis::Stochastic::EstimateModel;

    struct Heard {
        Kinesis::MotionChannel<double> channel { Model::EWM_VARIANCE, 1, 0.22, 4 };
        std::vector<double> past;
        float behind {}, sure {}; ///< moments behind the first of its kind, and how certain that is
    };

    std::array<Heard, crowd.voices> voices;
    std::array<glm::vec4, crowd.voices> now {}; ///< level, how fast it changes, behind, sure
    float together {};
    int moment {};

    void hear(const std::array<double, crowd.voices>& levels)
    {
        for (int i = 0; i < crowd.voices; ++i) {
            auto& voice = voices[i];
            voice.channel.update(levels[i], ear.step);
            const double level = voice.channel.history().newest();
            voice.past.push_back(level);
            if (voice.past.size() > ear.remembers) {
                voice.past.erase(voice.past.begin());
            }
            now[i] = glm::vec4(level, voice.channel.derivative<1>(), voice.behind, voice.sure);
        }
        if (++moment % 12 == 0 && voices[0].past.size() == ear.remembers) {
            relate();
        }
    }

private:
    void relate()
    {
        std::array<std::span<const double>, crowd.voices> all;
        std::ranges::transform(voices, all.begin(), &Heard::past);
        const float whole = Kinesis::coherence(all);
        together = glm::mix(together, whole, 0.2F);

        for (int i = 0; i < crowd.voices; ++i) {
            float behind = 0.0F, sure = 0.0F;
            for (int j = 0; j < crowd.voices; ++j) {
                if (i == j) {
                    continue;
                }
                const auto found = Kinesis::relation_lag(all[j], all[i], ear.reach);
                const float strength = glm::smoothstep(0.55, 0.8, found.strength);
                sure = std::max(sure, strength);
                behind += j == 0 ? strength * found.lag : 0.0F;
            }
            voices[i].behind = glm::mix(voices[i].behind, behind, 0.25F);
            voices[i].sure = glm::mix(voices[i].sure, sure, 0.25F);
        }
    }
};
