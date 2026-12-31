#pragma once

#include "choice.hpp"

#include "MayaFlux/Kinesis/Stochastic/Weights.hpp"

using Kinesis::Stochastic::Weights;

/** @brief A pitch, said as somewhere between two tones, so that it follows when they are moved. */
struct Between {
    size_t a = 1, b = 1;
    double mix = 0.0;

    size_t nearest() const { return mix < 0.5 ? a : b; }
};

/** @brief Nine tones. How high one stands is its pitch, and the ragas say where it may stand. */
struct Ground {
    /// Where your hand has left each tone. Up is higher in pitch, and home is 0
    const std::vector<double> began { -0.415, 0.0, 0.17, 0.263, 0.415, 0.585, 0.737, 0.848, 1.0 };
    std::vector<double> wished = began;
    std::vector<double> aims = began; ///< the nearest pitch there is to that
    std::array<std::atomic<double>, 9> pitch {}; ///< and where it is now, on its way
    std::vector<float> across { -0.45F, 0.02F, 0.5F, -0.3F, 0.18F, -0.42F, 0.52F, -0.08F, 0.34F };
    std::vector<glm::vec2> places = std::vector<glm::vec2>(9);
    std::shared_ptr<Weights> worn = std::make_shared<Weights>(9, 9);
    Weights far { 9, 9 }; ///< Quarter matras from each to each. A long way takes longer
    Weights ways { 9, 9 }; ///< Where one may go: on, or back the way you came, or wait

    float high(double pitch) const { return -0.42F + 1.22F * pitch; }

    /** @brief The nearest pitch in any ticked raga. If none is ticked, it stays where it is put. */
    double settle(double wish, const Choice& choice, Way way) const
    {
        double best = wish, least = 1e9;
        for (size_t i = 0; i < ragas.size(); ++i) {
            if (choice.ticked(i)) {
                for (const double there : pitches(ragas[i], way)) {
                    if (std::abs(there - wish) < least) {
                        best = there;
                        least = std::abs(there - wish);
                    }
                }
            }
        }
        return best;
    }

    /** @brief The boxes have changed, so every tone looks for its place again. */
    void settle_all(const Choice& choice)
    {
        for (size_t i = 0; i < 9; ++i) {
            aims[i] = settle(wished[i], choice, Way::Either);
        }
    }

    size_t nearest(glm::vec2 to) const
    {
        const auto far = [to](glm::vec2 place) { return glm::distance(place, to); };
        return std::ranges::min_element(places, {}, far) - places.begin();
    }

    /** @brief The pitch where your hand is. Between two tones it is between them. */
    double sounding(glm::vec2 at) const
    {
        double sum = 0.0, all = 1e-300;
        for (size_t i = 0; i < 9; ++i) {
            const double near = std::exp(-glm::distance(places[i], at) / 0.05);
            sum += near * pitch[i];
            all += near;
        }
        return sum / all;
    }

    /** @brief What is at this height, whatever is beside it. Close to a tone, it is the tone. */
    Between between(float y) const
    {
        const double wish = (y + 0.42) / 1.22;
        std::array<size_t, 9> order { 0, 1, 2, 3, 4, 5, 6, 7, 8 };
        const auto off = [&](size_t i) { return std::abs(pitch[i] - wish); };
        std::ranges::partial_sort(order, order.begin() + 2, {}, off);
        const double a = off(order[0]), b = off(order[1]);
        const double part = std::clamp((a / (a + b + 1e-9) - 0.1) / 0.4, 0.0, 1.0);
        const bool turned = order[0] > order[1]; // the same two always the same way round
        const double mix = 0.5 * part * part * (3.0 - 2.0 * part);
        return turned ? Between { order[1], order[0], 1.0 - mix }
                      : Between { order[0], order[1], mix };
    }

    double sounding(const Between& where) const
    {
        return std::lerp(pitch[where.a].load(), pitch[where.b].load(), where.mix);
    }

    void wear(size_t from, size_t to, double more)
    {
        (*worn)(from, to) = std::min(1.0, worn->get(from, to) + more);
    }

    /** @brief Once a frame: every tone nearer its pitch, and what nobody walks forgotten. */
    void go_on(double seconds)
    {
        for (size_t i = 0; i < 9; ++i) {
            pitch[i] = pitch[i] + (aims[i] - pitch[i]) * (1.0 - std::exp(-12.0 * seconds));
            places[i] = { across[i], high(pitch[i]) };
        }
        const glm::vec2 shape(16.0F / 9.0F, 1.0F);
        for (size_t from = 0; from < 9; ++from) {
            double any = 0.0;
            for (size_t to = 0; to < 9; ++to) {
                const double still = worn->get(from, to) * std::exp(-seconds / 9.0);
                (*worn)(from, to) = still < 0.05 ? 0.0 : still;
                const glm::vec2 way = shape * (places[to] - places[from]);
                far(from, to) = std::max(1.0, std::round(2.2 + 6.0 * glm::length(way)));
                if (to != from) {
                    ways(from, to) = worn->get(from, to) + 0.35 * worn->get(to, from);
                    any += ways.get(from, to);
                }
            }
            far(from, from) = 1.0;
            ways(from, from) = 0.12 * any;
        }
    }
};
