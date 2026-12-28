#include "MayaFlux/MayaFlux.hpp"

void settings()
{
}

void compose()
{
    const glm::vec4 amber(1.0F, 0.6F, 0.2F, 1.0F);

    auto window = create_window({ .title = "It follows you", .width = 1280, .height = 720 });
    window->show();

    auto dots = vega.PointCollectionNode();
    dots->add_point({ .color = amber, .size = 36.0F });

    auto drawn = vega.GeometryBuffer(dots | Graphics) | Graphics;
    drawn->setup_rendering({ .target_window = window });

    on_mouse_move(window, [dots, window, amber](double x, double y) {
        const auto hand = normalize_coords(x, y, window);
        dots->update_point(0, { .position = hand, .color = amber, .size = 36.0F });
    });
}
