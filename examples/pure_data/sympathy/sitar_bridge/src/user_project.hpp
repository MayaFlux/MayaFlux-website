#include "MayaFlux/MayaFlux.hpp"

void settings()
{
}

/** @brief A string: what it did one swing ago, a little softer, again and again. */
struct String {
    std::shared_ptr<Buffers::AudioBuffer> sound;
    double swing; ///< Samples in one swing
    double left = 0.0; ///< How much of a pluck is still to come
    std::vector<double> bridge = Kinesis::Discrete::hysteresis_gate_state(0.008, 0.02);
    double touched = 0.0;

    String(double hz, double seconds, uint32_t ear)
        : sound(vega.AudioBuffer() | Audio[ear])
        , swing(48000.0 / hz)
    {
        const double keep = std::pow(10.0, -3.0 / (hz * seconds));
        auto again = [this, keep](double, std::span<const double> past, std::span<double>) {
            return touch(pulled() + keep * (0.97 * past[0] + 0.03 * past[1]));
        };
        const std::vector ago { swing, swing + 1.0 };
        create_processor<Buffers::FeedbackProcessor>(sound, again, ago)->set_interpolation(3);
    }

    void pluck() { left = 1.0; }

    /** @brief The shape a finger pulls it into, close to one end, and lets go. */
    double pulled()
    {
        if (left <= 0.0) {
            return 0.0;
        }
        left -= 1.0 / swing;
        return 0.4 * (std::min(left / 0.89, (1.0 - left) / 0.11) - 0.5);
    }

    /** @brief It clicks when it meets the bridge, and again when it leaves. */
    double touch(double here)
    {
        const double touches = Kinesis::Discrete::hysteresis_gate(here, bridge);
        const double click = 0.02 * (touches - touched);
        touched = touches;
        return here - click;
    }
};

void compose()
{
    auto& left = make_persistent<String>(146.8, 6.0, 0U);
    auto& right = make_persistent<String>(147.1, 6.0, 1U);

    schedule_metro(5.0, [&left, &right] { left.pluck(); right.pluck(); }, "pluck");
}
