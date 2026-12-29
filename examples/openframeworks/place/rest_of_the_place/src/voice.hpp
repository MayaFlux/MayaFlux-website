#pragma once

#include "world.hpp"

/** Reads the string there and back as a wave. A string that lies still is silent. */
struct Voice {
    std::array<std::atomic<double>, string.points> wave {};
    std::atomic<double> loud { 0.0 };

    Voice(float pitch, std::initializer_list<uint32_t> ears)
    {
        auto read = vega.Polynomial([this, level = 0.0, now = std::array<double, string.points> {},
                                        turn = size_t { 0 }](double t) mutable {
            level += 0.0004 * (loud - level);
            now[turn] += 0.12 * (wave[turn] - now[turn]);
            turn = (turn + 1) % string.points;
            const double along = Kinesis::ping_pong(2.0 * t, 0.0, 1.0);
            return 0.2 * level * Kinesis::soft_clip(0.5 * Kinesis::sample_table(now, along));
        });
        (vega.Phasor(pitch, 1.0F) >> read) | Audio[ears];
    }

    /** Takes how each point moves against the whole, so its slow swing is not heard. */
    void hear(const World& world, double level)
    {
        double whole = 0.0, rough = 0.0;
        for (const float speed : world.speed) {
            whole += speed / string.points;
        }
        for (int i = 0; i < string.points; ++i) {
            wave[i] = world.speed[i] - whole;
            rough += wave[i] * wave[i] / string.points;
        }
        loud = level * Kinesis::smoothstep(0.3, 4.0, std::sqrt(rough));
    }
};

/** One short note. */
inline void note(float pitch, double level, double seconds)
{
    auto sine = vega.Sine(pitch);
    sine->set_amplitude(level);
    sine >> Time(seconds) | Audio[{ 0, 1 }];
}
