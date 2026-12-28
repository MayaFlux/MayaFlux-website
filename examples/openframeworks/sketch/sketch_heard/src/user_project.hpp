#include "MayaFlux/MayaFlux.hpp"

void settings()
{
}

/** @brief The numbers worth changing first. */
constexpr struct {
    size_t remembered = 900; ///< Places kept, about fifteen seconds of moving
    size_t stretch = 128; ///< Places that make one tone, about two seconds
} life;

/**
 * @brief A stretch of the path, read there and back as a tone.
 *
 * Across is what the left ear hears, up is what the right ear hears.
 */
struct Voice {
    using Shape = std::array<double, life.stretch>;

    std::array<std::array<std::atomic<float>, life.stretch>, 2> wave {};
    std::atomic<double> loud { 0.0 };
    std::shared_ptr<Nodes::Constant> pitch = vega.Constant(110.0);

    Voice()
    {
        std::vector<double> a, b;
        Kinesis::Discrete::one_pole(0.9997, a, b);

        for (const uint32_t ear : { 0U, 1U }) {
            auto along = vega.Phasor(vega.IIR(pitch, a, b), 0.0F);
            auto read = vega.Polynomial([this, ear, level = 0.0, now = Shape {},
                                            turn = size_t { 0 }](double t) mutable {
                level += 0.0005 * (loud - level);
                now[turn] += 0.02 * (wave[ear][turn] - now[turn]);
                turn = (turn + 1) % life.stretch;

                const double place = (1.0 - std::abs(2.0 * t - 1.0)) * (life.stretch - 1);
                const size_t near = std::min<size_t>(place, life.stretch - 2);
                return 0.25 * level * std::lerp(now[near], now[near + 1], place - near);
            });
            (along >> read) | Audio[ear];
        }
    }

    /** @brief Take these places as the wave: long ones sound low, quick ones loud. */
    void sing(std::span<const Kakshya::LineVertex> places)
    {
        glm::vec3 low = places[0].position, high = low;
        float length = 0.1F;
        for (size_t i = 1; i < places.size(); ++i) {
            low = glm::min(low, places[i].position);
            high = glm::max(high, places[i].position);
            length += glm::distance(places[i].position, places[i - 1].position);
        }

        const auto middle = 0.5F * (low + high);
        const auto reach = glm::max(0.5F * (high - low), glm::vec3(0.05F));
        for (size_t i = 0; i < life.stretch; ++i) {
            const auto& place = places[i * places.size() / life.stretch];
            const auto shape = (place.position - middle) / reach;
            wave[0][i] = shape.x;
            wave[1][i] = shape.y;
        }
        pitch->set_constant(std::clamp(330.0 / length, 55.0, 440.0));
        loud = std::min(1.0F, 14.0F * glm::distance(places[0].position, places[1].position));
    }

    void rest() { loud = 0.0; }
};

void compose()
{
    const glm::vec4 amber(1.0F, 0.6F, 0.2F, 1.0F);

    auto window = create_window({ .title = "You hear it", .width = 1280, .height = 720 });
    window->show();

    auto path = vega.PathGeneratorNode(Kinesis::InterpolationMode::LINEAR, 2, life.remembered);
    auto line = vega.GeometryBuffer(path | Graphics) | Graphics;
    line->setup_rendering({ .target_window = window });

    auto dots = vega.PointCollectionNode();
    dots->add_point({ .color = amber, .size = 36.0F });
    dots->add_point({ .position = { 2.0F, 0.0F, 0.0F }, .size = 20.0F }); // out of sight at first

    auto drawn = vega.GeometryBuffer(dots | Graphics) | Graphics;
    drawn->setup_rendering({ .target_window = window });

    on_mouse_move(window, [dots, window, amber](double x, double y) {
        const auto hand = normalize_coords(x, y, window);
        dots->update_point(0, { .position = hand, .color = amber, .size = 36.0F });
    });

    auto& before = make_persistent(glm::vec3(0.0F));
    auto& back = make_persistent(size_t { 0 });
    auto& yours = make_persistent<Voice>();
    auto& answer = make_persistent<Voice>();

    schedule_metro(1.0 / 60.0, [path, dots, amber, &before, &back, &yours, &answer] {
        const auto hand = dots->get_point(0).position;
        const bool moving = glm::distance(hand, before) > 0.002F;
        if (moving) {
            path->add_control_point({ .position = hand, .color = 0.3F * amber });
            before = hand;
            ++back;
        }

        const auto places = path->get_control_points();
        const std::span all(places);
        if (moving && places.size() > 1) {
            yours.sing(all.first(std::min(places.size(), life.stretch)));
        } else {
            yours.rest();
        }

        if (places.size() <= life.stretch) {
            return;
        }

        const size_t oldest = places.size() - life.stretch;
        back = back == 0 ? oldest : std::min(back - 1, oldest);
        dots->update_point(1, { .position = places[back].position, .size = 20.0F });
        answer.sing(all.subspan(back, life.stretch));
    }, "remember", Vruta::ProcessingToken::FRAME_ACCURATE);
}
