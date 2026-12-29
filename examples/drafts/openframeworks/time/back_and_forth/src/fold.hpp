#pragma once

#include "ear.hpp"

#include "MayaFlux/Kinesis/FeatureExtent.hpp"

constexpr struct {
    double waits = 7.0; ///< how much being kept waiting swells it
    double hurries = 5.0; ///< how much coming sooner or later than last time pushes it
    double home = 1.6; ///< what brings it back
    double stiff = 0.3; ///< and more so the further it has gone
    double drag = 0.9;
    double joins = 5.0; ///< how much those who belong together feel the same
    double strays = 2.4; ///< how much chance there is, one draw for all who belong together
    double most = 0.42; ///< how much longer or shorter anything can get
} fold;

/**
 * @brief How long it feels to each of them, which is seen and heard.
 *
 * The picture is bent by it, and the voices draw out their words and pauses by it. What they do
 * then is what they are heard doing, and that pushes it again. Neither side leads.
 */
struct Fold {
    struct Own {
        double felt {}, goes {}; ///< above zero is long
        double quiet {}, usual { 1.0 }; ///< seconds since it spoke, and between its words as a rule
        Kinesis::ThresholdLatch speaks { 0.35, 0.12 };
        Kinesis::MotionChannel<double> gaps { Ear::Model::EWM_VARIANCE, 1, 0.6, 4 };
        bool spoke {};
    };
    std::array<Own, crowd.voices> all;

    void feel(const Ear& heard)
    {
        double shared = 0.0, weight = 1e-6;
        for (int i = 0; i < crowd.voices; ++i) {
            shared += heard.voices[i].sure * all[i].felt;
            weight += heard.voices[i].sure;
        }
        shared /= weight;
        const double common = get_gaussian_random(-1.0, 1.0);

        for (int i = 0; i < crowd.voices; ++i) {
            auto& own = all[i];
            const double sure = heard.voices[i].sure;
            double push = fold.waits * glm::smoothstep(1.1, 2.2, own.quiet / own.usual);

            const bool speaks = own.speaks.update(heard.voices[i].past.back());
            if (speaks && !own.spoke) {
                own.gaps.update(own.quiet, 1.0);
                own.goes += fold.hurries * std::clamp(own.gaps.derivative<1>(), -0.4, 0.4);
                own.usual = std::lerp(own.usual, std::max(own.quiet, 0.3), 0.3);
                own.quiet = 0.0;
            }
            own.spoke = speaks;
            own.quiet += ear.step;

            push += fold.joins * sure * (shared - own.felt) - fold.drag * own.goes;
            push -= (fold.home + fold.stiff * own.felt * own.felt) * own.felt;
            own.goes += ear.step * push;
            const double chance = std::lerp(get_gaussian_random(-1.0, 1.0), common, sure);
            own.goes += std::sqrt(ear.step) * fold.strays * chance;
            own.felt += ear.step * own.goes;
        }
    }

    /** How much longer everything is to one of them, one being as long as it is. */
    [[nodiscard]] double stretch(int who) const { return 1.0 + fold.most * std::tanh(all[who].felt); }
};
