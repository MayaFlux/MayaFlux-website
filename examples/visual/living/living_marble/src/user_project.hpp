#include "MayaFlux/MayaFlux.hpp"
#include "MayaFlux/SimulationIncludes.hpp"

void settings()
{
}

/** How fine the bath is, and the measure of what touches it. */
constexpr struct {
    uint32_t columns = 960;
    uint32_t rows = 540;
    float step = 1.0F / 60.0F;
    uint32_t pressure_passes = 30;
    size_t most_tines = 32;
    float drop = 0.16F;
    float drop_step = 1.25F;
    float comb_turns_after = 0.03F;
    float depth = 0.12F;
    float ink_body = 0.45F;
    float ink_body_step = 0.11F;
} bath;

glm::vec3 ink_colour(size_t which)
{
    constexpr std::array<glm::vec3, 6> inks {
        glm::vec3(0.72F, 0.05F, 0.07F),
        glm::vec3(0.95F, 0.63F, 0.08F),
        glm::vec3(0.05F, 0.16F, 0.68F),
        glm::vec3(0.93F, 0.89F, 0.78F),
        glm::vec3(0.02F, 0.46F, 0.40F),
        glm::vec3(0.03F, 0.02F, 0.07F),
    };
    return Kinesis::srgb_to_linear(inks[which % inks.size()]);
}

/** What touches the bath in one step, laid out as tines.comp and drop.comp read it. */
struct Touch {
    std::vector<glm::vec4> tines = std::vector<glm::vec4>(2 * bath.most_tines);
    std::vector<glm::vec4> drop = std::vector<glm::vec4>(2);
    size_t used {};

    void lift()
    {
        std::ranges::fill(tines, glm::vec4(0.0F));
        std::ranges::fill(drop, glm::vec4(0.0F));
        used = 0;
    }

    void draw(glm::vec2 from, glm::vec2 to, float width)
    {
        if (used < bath.most_tines) {
            tines[2 * used] = glm::vec4(from, to);
            tines[2 * used + 1] = glm::vec4((to - from) / bath.step, width, 0.0F);
            ++used;
        }
    }

    /** Still water again: a negative size tells both shaders to start over. */
    void wash(glm::vec3 water)
    {
        tines[1] = glm::vec4(0.0F, 0.0F, -1.0F, 0.0F);
        drop[0] = glm::vec4(0.0F, 0.0F, -1.0F, 0.0F);
        drop[1] = glm::vec4(water, bath.depth);
    }

    void pour(glm::vec2 place, float radius, size_t which)
    {
        const float body = bath.ink_body + bath.ink_body_step * (which % 5);
        drop[0] = glm::vec4(place, radius, 0.0F);
        drop[1] = glm::vec4(ink_colour(which), body);
    }
};

/** A stylus is a comb of one tine. */
struct Tool {
    int tines;
    float spacing;
    float width;
};

constexpr std::array<Tool, 3> tools { {
    { 1, 0.0F, 0.035F },
    { 9, 0.34F, 0.016F },
    { 21, 0.12F, 0.012F },
} };

/** Everything the program keeps between steps, and what one step does with it. */
struct Session {
    Touch touch;
    glm::vec3 water = Kinesis::srgb_to_linear({ 0.05F, 0.05F, 0.10F });
    glm::vec2 pointer {};
    glm::vec2 drawn {};
    glm::vec2 pressed {};
    std::optional<glm::vec2> across;
    float size = bath.drop;
    size_t dropped {};
    bool held {};
    std::atomic<size_t> tool {};
    std::atomic<int> ink { -1 };
    std::atomic<bool> drop_wanted {};
    std::atomic<bool> wash_wanted {};

    /** A comb lies across the way the drag first went, and keeps that bearing. */
    void drag()
    {
        const Tool in_hand = tools[tool];
        if (in_hand.tines == 1) {
            touch.draw(drawn, pointer, in_hand.width);
            return;
        }
        if (!across && glm::distance(pointer, pressed) > bath.comb_turns_after) {
            const glm::vec2 way = glm::normalize(pointer - pressed);
            across = glm::vec2(-way.y, way.x);
        }
        if (!across) {
            return;
        }
        for (int k = 0; k < in_hand.tines; ++k) {
            const glm::vec2 side = (k - 0.5F * (in_hand.tines - 1)) * in_hand.spacing * *across;
            touch.draw(drawn + side, pointer + side, in_hand.width);
        }
    }

    void step()
    {
        touch.lift();
        if (wash_wanted.exchange(false)) {
            touch.wash(water);
            return;
        }
        if (held) {
            drag();
        }
        drawn = pointer;

        if (drop_wanted.exchange(false)) {
            const size_t which = ink < 0 ? dropped++ : ink.load();
            touch.pour(pointer, size, which);
        }
    }
};

/**
 * @brief A bath and your hand. Nothing moves until you move it.
 *
 * Space drops ink under the pointer. 1 to 6 choose an ink, 0 takes them in turn, Up and Down
 * change the size of a drop. Drag with the left button: Z is a stylus, X a wide comb, C a fine
 * comb. R washes the bath. Fly with W A S D and Q E, turn with the right button.
 */
void compose()
{
    auto window = create_window({ "Marbling", 1280, 720 });

    const Kinesis::Lattice3D lattice {
        .resolution = { bath.columns, bath.rows, 1U },
        .bounds = { .min = { -1.6F, -0.9F, 0.0F }, .max = { 1.6F, 0.9F, 0.4F } },
    };
    auto volume = vega.VolumeGridBuffer(lattice);

    const auto velocity = volume->declare_vector("velocity");
    const auto divergence = volume->declare_scratch("divergence");
    const auto pressure = volume->declare_scalar("pressure");
    const auto paint = volume->declare_vector("ink");

    volume | Graphics;

    volume->seed(velocity, Kinesis::VectorField { [](glm::vec3) { return glm::vec3(0.0F); } });
    volume->seed(pressure, Kinesis::SpatialField { [](glm::vec3) { return 0.0F; } });

    auto& session = make_persistent<Session>();

    const std::vector<glm::vec4> still(
        size_t { bath.columns } * bath.rows, glm::vec4(session.water, bath.depth));
    volume->seed_raw(paint, still.data(), volume->get_field_bytes(paint));

    auto tines = volume->influx(velocity, {}, "tines.comp.spv");
    tines->add_binding("tines", { 0, 4 });
    tines->feed("tines", [&session] { return Kakshya::DataVariant(session.touch.tines); });

    auto drop = volume->influx(paint, {}, "drop.comp.spv");
    drop->add_binding("drop", { 0, 4 });
    drop->feed("drop", [&session] { return Kakshya::DataVariant(session.touch.drop); });

    volume->setup_flow({
        .velocity = velocity,
        .divergence = divergence,
        .pressure = pressure,
        .jacobi_iterations = bath.pressure_passes,
    });

    auto carry = create_processor<Buffers::AdvectProcessor>(
        volume, "velocity", "ink", "ink_advect.comp.spv");
    carry->set_time_step(bath.step);

    auto picture = std::make_shared<Buffers::RaymarchBuffer>(
                       lattice,
                       [volume] { return volume->read_handle("ink"); },
                       volume->get_field_bytes("ink"))
        | Graphics;

    picture->setup_rendering({ .target_window = window, .fragment_shader = "bath.frag.spv" });

    const float tilt = 0.56F;
    const auto eye = bind_fly_preset(window, picture->get_render_processor(), {
        .initial_eye = 2.22F * glm::vec3(0.0F, -std::sin(tilt), std::cos(tilt)),
        .initial_target = glm::vec3(0.0F, -0.06F, 0.0F),
        .fov_radians = 0.72F,
        .near_plane = 0.05F,
        .move_speed = 1.0F,
    });

    picture->get_render_processor()->set_view_cell(
        eye.first, false, Portal::Graphics::CullMode::FRONT);

    attach_quick_process(
        [&session](const std::shared_ptr<Buffers::VKBuffer>&) { session.step(); }, volume);

    const auto aim = [window, eye](double x, double y) {
        const auto [placement, frustum] = eye.first->read();
        const auto& state = window->get_state();
        const float aspect = 16.0F / 9.0F;
        const auto ray = Kinesis::screen_to_ray(x, y, state.current_width, state.current_height,
            Kinesis::view_from_frustum(placement, frustum, aspect));
        const auto along = Kinesis::ray_plane_parameter(
            ray, { 0.0F, 0.0F, 0.08F }, { 0.0F, 0.0F, 1.0F });
        return along ? glm::vec2(ray.origin + *along * ray.direction) : glm::vec2(0.0F);
    };

    on_mouse_move(window, [&session, aim](double x, double y) { session.pointer = aim(x, y); });

    on_mouse_drag(window, IO::MouseButtons::Left, nullptr,
        [&session, aim](double x, double y) {
            session.pointer = session.drawn = session.pressed = aim(x, y);
            session.across.reset();
            session.held = true;
        },
        [&session](double, double) { session.held = false; });

    on_key_pressed(window, IO::Keys::Space, [&session] { session.drop_wanted = true; });
    on_key_pressed(window, IO::Keys::R, [&session] { session.wash_wanted = true; });

    on_key_pressed(window, IO::Keys::Up, [&session] { session.size *= bath.drop_step; });
    on_key_pressed(window, IO::Keys::Down, [&session] { session.size /= bath.drop_step; });

    const std::array tool_keys { IO::Keys::Z, IO::Keys::X, IO::Keys::C };
    for (size_t k = 0; k < tool_keys.size(); ++k) {
        on_key_pressed(window, tool_keys[k], [&session, k] { session.tool = k; });
    }

    const std::array ink_keys { IO::Keys::N0, IO::Keys::N1, IO::Keys::N2, IO::Keys::N3,
        IO::Keys::N4, IO::Keys::N5, IO::Keys::N6 };
    for (int k = 0; k < 7; ++k) {
        on_key_pressed(window, ink_keys[k], [&session, k] { session.ink = k - 1; });
    }

    window->show();
}
