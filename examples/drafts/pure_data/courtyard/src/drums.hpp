#pragma once

#include "skin.hpp"

/** @brief The four of them. They know how to play, and wait to be told when. */
struct Drums {
    Skin jembe {
        { 76.0, 0.075 },
        { 312.0, 0.06 },
        { 497.0, 0.042 },
        { 668.0, 0.034 },
        { 905.0, 0.026 },
    };

    Skin low {
        { 88.0, 0.17 },
        { 141.0, 0.1 },
        { 197.0, 0.1 },
        { 262.0, 0.06 },
        { 345.0, 0.04 },
    };

    Skin second {
        { 88.0, 0.07 },
        { 371.0, 0.05 },
        { 590.0, 0.04 },
        { 794.0, 0.03 },
        { 1076.0, 0.02 },
    };

    Skin iron {
        { 1630.0, 0.16 },
        { 2710.0, 0.1 },
        { 3890.0, 0.07 },
        { 5240.0, 0.05 },
        { 6900.0, 0.03 },
    };

    std::shared_ptr<Counter> gap = vega.Counter(seconds_to_samples(0.192));

    std::shared_ptr<Counter> strokes = vega.Counter(12);

    std::shared_ptr<Logic> inside
        = vega.Logic(Kinesis::Discrete::window_comparator, 3) | Audio[{ 0, 1 }];

    std::shared_ptr<Constant> from = vega.Constant(0.0);
    std::shared_ptr<Constant> until = vega.Constant(0.0);

    std::shared_ptr<Logic> louder
        = vega.Logic(Kinesis::Discrete::comparator, 2,
              Kinesis::Discrete::comparator_state(0.03))
        | Audio[{ 0, 1 }];

    std::shared_ptr<Constant> over = vega.Constant(0.0);
    std::shared_ptr<Constant> under = vega.Constant(0.0);

    Kinesis::TimeMap beat = Kinesis::TimeMaps::linear(0.577, 0.577, 1.0);

    Kinesis::TimeMap room
        = Kinesis::TimeMaps::triangle(0.045, 0.11, 0.009, 0.08);

    double gone = 0.0; ///< all the gaps since the beat was last changed

    bool playing = false;
    bool joined = false; ///< the second one, and the iron with it
    bool ends = false; ///< on the next first stroke

    Drums()
    {
        counts();
        plays();
        weaves();
        overhears();
    }

    void starts()
    {
        paced(Kinesis::TimeMaps::linear(0.577, 0.577, 1.0));
        strokes->reset();

        playing = true;
        joined = false;
        ends = false;
    }

    void paced(const Kinesis::TimeMap& how)
    {
        beat = how;
        gone = 0.0;
    }

    /** @brief Whether the line has just come round. */
    bool at_the_top() const { return playing && strokes->get_count() == 0; }

    /** @brief Each time the gap is over there is a stroke, and a new gap. */
    void counts()
    {
        gap->on_wrap([this](auto&) {
            if (!playing) {
                return;
            }

            gone += lasts();
            strokes->process_sample();
            gap->set_modulo(seconds_to_samples(lasts()));

            const double air = room(gone) / lasts();
            from->set_constant(air);
            until->set_constant(1.0 - air);
        });
    }

    /** @brief From this stroke to the next, in seconds. */
    double lasts() const
    {
        const std::array parts { 0.22, 0.34, 0.44 };

        return beat(gone) * parts[strokes->get_count() % 3];
    }

    /** @brief A line of twelve on the jembe, and the low one on every beat. */
    void plays()
    {
        strokes->on_increment([this](auto&) {
            const auto& [bass, tone, slap] = with;

            const std::array line {
                tone, tone, slap,
                tone, tone, slap,
                bass, tone, slap,
                tone, slap, slap
            };

            const auto now = strokes->get_count();
            jembe.strike(line[now], get_uniform_random(0.75, 1.0));

            crosses(jembe, now % 2 == 0);
            crosses(second, now % 2 == 1);

            playing = !(ends && now == 0);
        });

        strokes->on_count(0, [this](auto&) { low.strike(with.bass); });
        strokes->on_count(3, [this](auto&) { low.strike(with.bass, 0.6); });
        strokes->on_count(6, [this](auto&) { low.strike(with.bass, 0.6); });
        strokes->on_count(9, [this](auto&) { low.strike(with.bass, 0.6); });
    }

    /** @brief One hand comes down when there is room, and the other when there is none again. */
    void weaves()
    {
        inside->exclude_output_from_graph();
        inside->set_input_nodes({ gap, from, until });

        inside->on_change_to(true, [this](auto&) {
            second.strike(with.slap, joined ? 0.7 : 0.0);
        });

        inside->on_change_to(false, [this](auto&) {
            second.strike(with.tone, joined ? 0.5 : 0.0);
        });
    }

    /** @brief The iron is struck when the second skin comes out over the first. */
    void overhears()
    {
        hears(second, over);
        hears(jembe, under);

        louder->exclude_output_from_graph();
        louder->set_input_nodes({ over, under });

        louder->on_change_to(true, [this](auto&) {
            iron.strike(with.slap, joined ? 0.8 : 0.0);
        });
    }

    /** @brief How loud a skin is, kept up to date by the skin. It jumps up, and sinks slowly. */
    void hears(const Skin& skin, const std::shared_ptr<Constant>& loud)
    {
        skin.sound->on_tick([loud](auto& now) {
            const double sinking = 0.9994 * loud->get_constant();
            loud->set_constant(std::max(std::abs(now.value), sinking));
        });
    }

    /** @brief From one ear to the other, for as long as it is until the next stroke. */
    void crosses(const Skin& skin, bool to_the_right)
    {
        const double seconds = lasts();

        auto left = Kinesis::TimeMaps::linear(0.15, 1.0, seconds);
        auto right = Kinesis::TimeMaps::linear(1.0, 0.15, seconds);

        if (to_the_right) {
            std::swap(left, right);
        }

        route_node(skin.sound, { { 0, left }, { 1, right } }, seconds);
    }
};
