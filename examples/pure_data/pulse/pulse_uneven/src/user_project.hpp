#include "MayaFlux/MayaFlux.hpp"

void settings()
{
}

/** @brief One way a skin can swing. The same line, for any pitch and any length. */
std::shared_ptr<Polynomial> swing(double hertz, double seconds)
{
    const double rate = Config::get_sample_rate();
    const double turn = Kinesis::Discrete::radians_per_sample(hertz, rate);
    const double keep = Kinesis::Discrete::pole_radius_from_decay(seconds, rate);

    const double push = std::sin(turn);
    const double last = 2.0 * keep * std::cos(turn);
    const double before = -keep * keep;
    const double tight = -2.0 * turn * turn;

    return vega.Polynomial(
        [=](std::span<double> y, std::span<double> under) {
            return under[0] * push * y[0]
                + last * y[1]
                + before * y[2]
                + tight * std::pow(y[1], 3);
        },
        PolynomialMode::RECURSIVE, 3, std::vector { 1.0 });
}

/** @brief A hand on a skin: how long, how roughly, and how much of each swing is under it. */
struct Touch {
    double stays;
    double rough;
    double hard;
    std::array<double, 5> under;
};

/** @brief The palm in the middle, fingers together near the edge, and fingers loose. */
constexpr struct {
    Touch bass { 0.006, 0.05, 0.75, { 1.0, 0.1, 0.02, 0.0, 0.0 } };

    Touch tone { 0.0022, 0.12, 0.42, { 0.08, 1.0, 0.3, 0.1, 0.03 } };

    Touch slap { 0.0007, 0.8, 0.34, { 0.02, 0.22, 0.75, 1.0, 0.85 } };
} with;

/** @brief Five swings of one skin, added up, and the hand on it. */
struct Skin {
    std::vector<std::shared_ptr<Polynomial>> swings;
    std::shared_ptr<Node> sound;

    Touch touch = with.tone;
    double since = 1.0; ///< the hand came down, in seconds
    double hard = 0.0;

    Skin(std::initializer_list<std::pair<double, double>> ways)
    {
        auto hand = vega.Polynomial([this](double) { return presses(); });

        for (const auto& [hertz, seconds] : ways) {
            auto one = swing(hertz, seconds);
            one->set_input_node(hand);

            swings.push_back(one);
            sound = sound ? sound + one : one;
        }

        sound | Audio[{ 0, 1 }];
    }

    void strike(const Touch& how, double loud = 1.0)
    {
        touch = how;
        hard = loud * how.hard;
        since = 0.0;

        for (size_t i = 0; i < swings.size(); ++i) {
            swings[i]->set_coefficients({ how.under[i] });
        }
    }

    /** @brief The hand comes down and is lifted again, and is never quite smooth. */
    double presses()
    {
        since += samples_to_seconds(1);

        if (since > touch.stays) {
            return 0.0;
        }

        const double along = since / touch.stays;
        const double press = 1.0 - std::cos(2.0 * std::numbers::pi * along);
        const double skids = 1.0 + 2.0 * touch.rough * get_uniform_random(-1.0, 1.0);

        return hard * press * skids / seconds_to_samples(touch.stays);
    }
};

/** @brief The same counter. Each time it is done, it is told how far to count next. */
struct Drums {
    Skin jembe {
        { 76.0, 0.075 },
        { 312.0, 0.06 },
        { 497.0, 0.042 },
        { 668.0, 0.034 },
        { 905.0, 0.026 },
    };

    std::shared_ptr<Counter> gap
        = vega.Counter(seconds_to_samples(0.192)) | Audio[{ 0, 1 }];

    size_t next = 0;

    Drums()
    {
        gap->exclude_output_from_graph();

        gap->on_wrap([this](auto&) {
            const std::array touches { with.tone, with.tone, with.slap };
            const std::array parts { 0.22, 0.34, 0.44 };

            jembe.strike(touches[next % 3]);
            gap->set_modulo(seconds_to_samples(0.577 * parts[next % 3]));
            ++next;
        });
    }
};

void compose()
{
    make_persistent<Drums>();
}
