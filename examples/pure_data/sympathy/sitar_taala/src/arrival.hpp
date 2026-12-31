#pragma once

#include "MayaFlux/MayaFlux.hpp"

#include "MayaFlux/Kinesis/Stochastic/Weights.hpp"

/**
 * @brief A wanderer with an appointment. It may go wherever it can still be home in time from.
 *
 * It knows nothing about music. Give it how likely every way is, how many beats each takes, and
 * where to be. With a long time left it hardly interferes. With little left, only the ways home
 * remain.
 */
struct Arrival {
    using Weights = Kinesis::Stochastic::Weights;

    size_t places, most;
    Weights chance; ///< Of being home exactly on time, by beats left and by place

    Arrival(size_t places, size_t most)
        : places(places)
        , most(most)
        , chance(most + 1, places)
    {
    }

    /** @brief Work back from the appointment, one beat at a time. */
    void prepare(const Weights& ways, const Weights& beats, size_t home)
    {
        chance.fill(0.0);
        chance(0, home) = 1.0;
        for (size_t left = 1; left <= most; ++left) {
            for (size_t from = 0; from < places; ++from) {
                double all = 0.0, sum = 0.0;
                for (size_t to = 0; to < places; ++to) {
                    all += ways.get(from, to);
                    sum += ways.get(from, to) * after(beats, from, to, left);
                }
                chance(left, from) = all > 0.0 ? sum / all : 0.0;
            }
        }
    }

    /** @brief How each way looks from here, with so many beats left. All zero if it is too late. */
    std::vector<double> odds(
        const Weights& ways, const Weights& beats, size_t from, size_t left) const
    {
        std::vector<double> found(places);
        for (size_t to = 0; to < places; ++to) {
            found[to] = ways.get(from, to) * after(beats, from, to, left);
        }
        return found;
    }

private:
    double after(const Weights& beats, size_t from, size_t to, size_t left) const
    {
        const size_t takes = beats.get(from, to);
        if (takes == left && from == to) {
            return 0.0; // to have been waiting there is not to arrive
        }
        return takes >= 1 && takes <= left ? chance.get(left - takes, to) : 0.0;
    }
};
