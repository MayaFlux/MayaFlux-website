#include "MayaFlux/MayaFlux.hpp"

void settings()
{
}

void compose()
{
    const glm::vec4 amber(1.0F, 0.6F, 0.2F, 1.0F);
    const size_t remembered = 900;

    auto window = create_window({ .title = "It remembers", .width = 1280, .height = 720 });
    window->show();

    auto path = vega.PathGeneratorNode(Kinesis::InterpolationMode::LINEAR, 2, remembered);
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

    schedule_metro(1.0 / 60.0, [path, dots, amber, &before, &back] {
        const auto hand = dots->get_point(0).position;
        if (glm::distance(hand, before) > 0.002F) {
            path->add_control_point({ .position = hand, .color = 0.3F * amber });
            before = hand;
            ++back;
        }

        const size_t kept = path->get_control_point_count();
        if (kept == 0) {
            return;
        }

        back = back == 0 ? kept - 1 : std::min(back, kept) - 1;
        const auto then = path->get_control_point(back).position;
        dots->update_point(1, { .position = then, .size = 20.0F });
    }, "remember", Vruta::ProcessingToken::FRAME_ACCURATE);
}
