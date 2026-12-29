#pragma once

#include "readers.hpp"

#include "MayaFlux/Kinesis/Covariation.hpp"
#include "MayaFlux/Kinesis/FeatureExtent.hpp"
#include "MayaFlux/Kinesis/MotionChannel.hpp"

constexpr struct {
    size_t remembers { 360 }; ///< moments it judges by
    int reach { 80 }; ///< moments one may be behind another
} ear;

/** @brief Finds out who does what another did a while before, only by listening. */
struct Ear {
    struct Heard {
        Kinesis::MotionChannel<double> level {
            Kinesis::Stochastic::EstimateModel::EWM_VARIANCE, 1, 0.12, 4
        };
        std::vector<double> past;
        float behind {}, sure {}; ///< moments behind another, and how certain that is
        float rib {}, seen {}; ///< a held note is seen as ribs, finer the higher it is
        Kinesis::ThresholdLatch speaks { 0.16, 0.08 };
    };
    std::array<Heard, circle.count> voices;
    int moment {};

    void hear(const Readers& readers)
    {
        for (int who = 0; who < circle.count; ++who) {
            auto& voice = voices[who];
            voice.level.update(std::min(9.0 * readers.seen[who].loud, 1.3), linen.step);
            const float level = voice.level.history().newest();
            voice.past.push_back(level);
            rib(voice, level, readers.seen[who].pitch);
            if (voice.past.size() > ear.remembers) {
                voice.past.erase(voice.past.begin());
            }
        }
        judge(++moment % circle.count); // one voice in each moment, so that no moment is long
    }

private:
    void rib(Heard& voice, float level, float pitch) const
    {
        const bool spoke = voice.speaks.engaged();
        const float finer = std::max(std::log2(pitch / 90.0F), 0.2F);
        voice.rib += linen.step * (0.35F + 0.75F * finer);
        if (voice.speaks.update(level) && !spoke) {
            voice.rib = 0.0F;
        }
        const float wave = std::cos(2.0F * std::numbers::pi_v<float> * voice.rib);
        voice.seen = level * (0.05F + 0.95F * Kinesis::smoothstep(-0.45F, 0.55F, wave));
    }

    void judge(int who)
    {
        auto& voice = voices[who];
        if (voice.past.size() < ear.remembers) {
            return;
        }
        double best = 0.0, behind = 0.0;
        for (int other = 0; other < circle.count; ++other) {
            if (other != who) {
                const auto found = Kinesis::relation_lag(voices[other].past, voice.past, ear.reach);
                if (found.strength > best) {
                    best = found.strength;
                    behind = found.lag;
                }
            }
        }
        const float sure = Kinesis::smoothstep(0.5, 0.8, best), late = behind;
        const float since = circle.count * linen.step; // everybody has their turn
        voice.sure = Kinesis::damp(voice.sure, sure, 1.0F, since);
        voice.behind = Kinesis::damp(voice.behind, sure * late, 1.6F, since);
    }
};
