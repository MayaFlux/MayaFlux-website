#include "MayaFlux/MayaFlux.hpp"
#include "MayaFlux/SimulationIncludes.hpp"

#include "MayaFlux/Kinesis/Discrete/Analysis.hpp"
#include "MayaFlux/Kinesis/Vision/PixelOps.hpp"

void settings()
{
}

using Grid = Buffers::RelaxationGridBuffer;
using Step = Buffers::RelaxationStepProcessor;

/** @brief The grid of cells and how fast it runs. */
constexpr struct {
    uint32_t columns = 420;
    uint32_t rows = 282;
    uint32_t steps_per_frame = 4;
    float half_width = 1.6F;
} sheet;

/** Seconds a picture is given to become a body before the next one is let in. */
constexpr size_t hold_seconds = 22;

/** A picture as the body is asked to be: each place's colour, and how fast it should grow. */
using Picture = std::vector<float>;

/** What is showing, what has been asked for, and how long it still has. */
struct Station {
    std::vector<Picture> pictures;
    size_t showing {};
    std::optional<size_t> next;
    size_t left = hold_seconds;

    void ask(size_t step)
    {
        const size_t which = (next.value_or(showing) + step) % pictures.size();
        next = which == showing ? std::nullopt : std::optional(which);
    }

    std::string notice() const
    {
        std::string text = std::format("NOW    picture {} of {}", showing + 1, pictures.size());
        if (next) {
            text += std::format("\nNEXT   picture {}, in {} s", *next + 1, left);
        }
        return text;
    }
};

/** The picture cropped to the sheet's shape and scaled to one pixel for each cell. */
std::vector<float> fitted(std::shared_ptr<Buffers::TextureBuffer> picture)
{
    using namespace Portal::Graphics;
    auto& loom = get_texture_manager();
    const uint32_t width = picture->get_width();
    const uint32_t height = picture->get_height();

    const auto whole = loom.create_2d(
        width, height, ImageFormat::RGBA8, picture->get_pixel_data().data());
    const auto small = loom.create_2d(sheet.columns, sheet.rows, ImageFormat::RGBA32F);
    const auto plan = SamplerForge::plan_fit(width, height, sheet.columns, sheet.rows, FitMode::COVER);
    for (const auto& blit : plan.blits) {
        loom.blit_layer(whole, small, blit);
    }

    std::vector<float> inks(size_t { 4 } * sheet.columns * sheet.rows);
    loom.download_data(small, inks.data(), inks.size() * sizeof(float));
    loom.release_image(whole);
    loom.release_image(small);
    return inks;
}

/** Let the darker half of the picture grow. */
Picture read_picture(std::shared_ptr<Buffers::TextureBuffer> image)
{
    const auto inks = fitted(image);
    const auto lights = Kinesis::Vision::rgba_to_gray(inks, sheet.columns, sheet.rows);
    const std::vector<double> ranked(lights.begin(), lights.end());
    constexpr uint32_t all = sheet.columns * sheet.rows;
    const float middle = Kinesis::Discrete::percentile(ranked, 1, all, all, 55.0).front();

    Picture picture;
    for (size_t i = 0; i < lights.size(); ++i) {
        const glm::vec3 colour = Kinesis::srgb_to_linear(
            { inks[4 * i], inks[4 * i + 1], inks[4 * i + 2] });
        const float rate = glm::clamp((middle - lights[i]) * 2.4F, 0.0F, 1.0F);
        picture.insert(picture.end(), { colour.r, colour.g, colour.b, rate });
    }
    return picture;
}

/** A flat sheet wearing the picture. */
std::vector<glm::mat4> sheet_from(const Picture& picture)
{
    std::vector<glm::mat4> cells;
    for (uint32_t y = 0; y < sheet.rows; ++y) {
        for (uint32_t x = 0; x < sheet.columns; ++x) {
            const float* ask = picture.data() + 4 * cells.size();
            const float grain = Kinesis::Stochastic::hashed_unit(cells.size()) - 0.5F;
            cells.emplace_back(
                glm::vec4(x - sheet.columns * 0.5F, sheet.rows * 0.5F - y, ask[3] + 0.2F * grain, 1.0F),
                glm::vec4(0.0F, 0.0F, 0.0F, ask[3]),
                glm::vec4(ask[0], ask[1], ask[2], 1.0F),
                glm::vec4(0.0F));
        }
    }
    return cells;
}

/**
 * @brief Choose pictures one after another, then cancel. One body passes from each to the next.
 *
 * Left and Right ask for another picture. A change waits until the one showing has had its time.
 * Hold the left button to grow what is under the pointer. R lays the sheet flat again.
 * Fly with W A S D and Q E, turn with the right button.
 */
void compose()
{
    auto& station = make_persistent(Station {});
    for (auto image = vega.read_image(); image; image = vega.read_image()) {
        station.pictures.push_back(read_picture(image));
    }
    if (station.pictures.empty()) {
        return;
    }

    constexpr uint32_t width = 1280;
    constexpr uint32_t height = 720;
    auto window = create_window({ "One body, many pictures", width, height });

    auto grid = vega.evolve(
        Grid::GridConfig {
            .width = sheet.columns,
            .height = sheet.rows,
            .rule = {
                .state = Kakshya::GpuDataFormat::MAT4_F32,
                .shader = "grow.comp.spv",
                .constants = std::vector<Grid::GridConfig::Constant>(10, 0.0F),
            },
            .emit = {
                .state = Kakshya::GpuDataFormat::MAT4_F32,
                .shader = "grow_emit.comp.spv",
            },
            .extent = sheet.half_width,
            .point_size = 8.0F,
        },
        { .target_window = window });

    const auto eye = bind_fly_preset(window, grid->get_render_processor(), {
        .initial_eye = glm::vec3(0.0F, 0.0F, 3.4F),
        .fov_radians = 0.75F,
        .near_plane = 0.05F,
        .move_speed = 1.0F,
    });

    auto& pointer = make_persistent(glm::vec2(0.0F));
    auto& held = make_persistent(false);
    const auto aim = [&, eye, window] {
        const auto [placement, frustum] = eye.first->read();
        const auto& state = window->get_state();
        const glm::vec2 area(state.current_width, state.current_height);
        return Kinesis::screen_to_ray(pointer.x, pointer.y, state.current_width,
            state.current_height, Kinesis::view_from_frustum(placement, frustum, area.x / area.y));
    };

    auto& running = make_persistent(false);
    auto& frame = make_persistent(0.0);

    const auto wire = [&](std::shared_ptr<Step> step) {
        step->set_step_predicate([&] { return running; });
        step->add_binding("wanted", { 0, 2 });
        step->feed("wanted", [&] {
            return Kakshya::DataVariant(station.pictures[station.showing]);
        });
        step->feed("from", [&, aim] {
            const glm::vec3 at = aim().origin * (sheet.columns / (2.0F * sheet.half_width));
            return Kakshya::GpuValue { glm::vec4(at, held ? 1.0F : 0.0F) };
        }, 16);
        step->feed("towards", [aim] {
            return Kakshya::GpuValue { glm::vec4(aim().direction, 0.0F) };
        }, 32);
    };
    wire(grid->step_processor());
    grid->step_processor()->feed("frame", [&] { return ++frame; }, 8);

    const auto first = sheet_from(station.pictures.front());
    grid->seed_state(first.data(), grid->get_state_bytes());

    for (uint32_t more = 1; more < sheet.steps_per_frame; ++more) {
        auto step = create_processor<Step>(grid, "grow.comp.spv");
        wire(step);
        step->set_push_constant_size(48);
        step->feed("frame", [&] { return frame; }, 8);
    }
    running = true;

    constexpr glm::uvec2 banner_size(640, 96);
    auto banner = Portal::Text::press(station.notice(), { .render_bounds = banner_size })
        | Graphics;
    const glm::vec2 share = glm::vec2(banner_size) / glm::vec2(width, height);
    banner->set_scale(share.x, share.y);
    banner->set_position(-0.425F, -0.867F);
    banner->setup_rendering({ .target_window = window });

    const auto announce = [&, banner] { Portal::Text::repress(banner, station.notice()); };

    Kriya::EventChain(get_scheduler(), "station", Vruta::ProcessingToken::FRAME_ACCURATE)
        .then([&, announce] { --station.left; announce(); }, 1.0)
        .repeat(hold_seconds - 1)
        .when([&] { return station.next.has_value(); },
            [&, announce] {
                station.showing = *station.next;
                station.next.reset();
                station.left = hold_seconds;
                announce();
            })
        .forever()
        .start();

    const auto ask = [&, announce](size_t step) {
        station.ask(step);
        announce();
    };
    on_key_pressed(window, IO::Keys::Right, [ask] { ask(1); });
    on_key_pressed(window, IO::Keys::Left, [&, ask] { ask(station.pictures.size() - 1); });

    on_mouse_move(window, [&](double x, double y) { pointer = { x, y }; });
    on_mouse_pressed(window, IO::MouseButtons::Left, [&](double, double) { held = true; });
    on_mouse_released(window, IO::MouseButtons::Left, [&](double, double) { held = false; });
    on_key_pressed(window, IO::Keys::R, [&, grid] {
        const auto flat = sheet_from(station.pictures[station.showing]);
        grid->seed_state(flat.data(), grid->get_state_bytes());
        frame = 0.0;
    });

    window->show();
}
