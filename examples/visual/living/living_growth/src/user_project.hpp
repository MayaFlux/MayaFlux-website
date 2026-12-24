#include "MayaFlux/MayaFlux.hpp"
#include "MayaFlux/SimulationIncludes.hpp"

void settings()
{
}

/** How fine the two grids are, and the measure of the body and of the hand. */

constexpr struct {
    uint32_t cells = 112;
    uint32_t mesh_cells = 64;
    float half = 2.2F;
    float body_half = 1.8F;
    size_t most_clay = 32;
    size_t most_urges = 12;
    float lump = 0.18F;
    float ease = 0.012F;
    float step = 1.0F / 60.0F;
    float dwell = 2.0F;
    float fade = 0.9985F;
    float rub = 0.32F;
    float lean = 0.12F;
    float turning = 0.02F;
    float tilting = 0.015F;
    float closing = 0.025F;
    float home_turn = 0.45F;
    float home_tilt = 0.32F;
    float home_away = 4.2F;
    float breath = 0.05F;
    float waste = 0.11F;
} form;

/** Where a hand has lingered: how strongly, what it asks for and which way it leans. */
struct Urge {
    glm::vec4 place {};
    glm::vec4 lean {};
};

struct Session {
    std::vector<glm::vec4> shape
        = std::vector<glm::vec4>(4 + form.most_clay + 2 * form.most_urges);
    std::deque<glm::vec4> clay;
    std::vector<Urge> urges = std::vector<Urge>(form.most_urges);
    glm::vec3 wanted { 1.0F, 0.0F, 0.0F };
    glm::vec3 weights { 1.0F, 0.0F, 0.0F };
    glm::vec3 eye {};
    glm::vec3 placed {};
    glm::vec3 began {};
    float turn = form.home_turn;
    float tilt = form.home_tilt;
    float away = form.home_away;
    double now {};
    uint32_t frame {};
    uint32_t epoch {};
    size_t urge {};
    bool dwelling {};
    std::shared_ptr<Buffers::ComputeMeshBuffer> stone;
    std::shared_ptr<Buffers::TextBuffer> caption;
    std::string said;
    glm::vec4 rubbing {};
    glm::vec4 pulse {};
    bool clearing {};
    bool stopped {};
    bool wild {};
    bool spaced {};
    bool fed {};

    Session() { shape[0] = glm::vec4(wanted, 0.0F); }

    glm::vec3 camera() const
    {
        return away * glm::vec3(std::cos(tilt) * std::sin(turn), std::sin(tilt),
            std::cos(tilt) * std::cos(turn));
    }

    Kinesis::ViewTransform view() const
    {
        const glm::vec3 from = camera();
        return Kinesis::look_at_perspective(
            from, glm::vec3(0.0F), 0.72F, 16.0F / 9.0F, 0.05F, 30.0F);
    }

    void add_clay(glm::vec3 at, float radius)
    {
        clay.emplace_back(at, radius);
        if (clay.size() > form.most_clay) {
            clay.pop_front();
        }
    }

    /** Linger at a place: the longer, the stronger. Moving while held leans the growth. */
    void linger(glm::vec3 at, int asks)
    {
        if (!dwelling) {
            dwelling = true;
            urge = (urge + 1) % form.most_urges;
            urges[urge] = {};
            began = at;
        }
        auto& here = urges[urge];
        const glm::vec3 moved = at - began;
        const float strength = std::min(1.0F, here.place.w + form.step / form.dwell);
        here.place = glm::vec4(began, strength);
        here.lean = glm::vec4(
            glm::length(moved) > form.lean ? glm::normalize(moved) : glm::vec3(0.0F), asks);
    }

    /** The hand and keys as they are now, asked once a step on the graphics thread. */
    void attend(const std::shared_ptr<Core::Window>& window)
    {
        auto& input = window->get_event_source();
        const auto held = [&input](IO::Keys key) { return input.is_key_pressed(key); };
        const auto pressed = [&input](IO::MouseButtons button) {
            return input.is_mouse_pressed(std::to_underlying(button));
        };
        const auto [x, y] = input.get_mouse_position();
        const auto& state = window->get_state();
        const auto ray = Kinesis::screen_to_ray(
            x, y, state.current_width, state.current_height, view());
        const auto along = Kinesis::ray_plane_parameter(
            ray, glm::vec3(0.0F), glm::normalize(ray.origin));
        const glm::vec3 at = along ? ray.origin + *along * ray.direction : glm::vec3(0.0F);
        const bool shift = held(IO::Keys::LShift) || held(IO::Keys::RShift);

        if (pressed(IO::MouseButtons::Left)) {
            if (glm::distance(at, placed) > 0.6F * form.lump) {
                add_clay(at, shift ? -form.lump : form.lump);
                placed = at;
            }
        } else {
            placed = glm::vec3(100.0F);
        }

        const bool urging = pressed(IO::MouseButtons::Right);
        rubbing = urging && shift ? glm::vec4(at, form.rub) : glm::vec4(0.0F);
        if (urging && !shift) {
            const std::array chords { IO::Keys::Z, IO::Keys::X, IO::Keys::C, IO::Keys::V };
            int asks = -1;
            for (int k = 0; k < 4; ++k) {
                asks = held(chords[k]) ? k + 1 : asks;
            }
            linger(at, asks);
        } else {
            dwelling = false;
        }

        turn += (held(IO::Keys::D) - held(IO::Keys::A)) * form.turning;
        tilt = glm::clamp(
            tilt + (held(IO::Keys::E) - held(IO::Keys::Q)) * form.tilting, -1.2F, 1.2F);
        away = glm::clamp(
            away + (held(IO::Keys::S) - held(IO::Keys::W)) * form.closing, 1.4F, 9.0F);

        const std::array bodies { IO::Keys::N1, IO::Keys::N2, IO::Keys::N3 };
        for (int k = 0; k < 3; ++k) {
            if (held(bodies[k])) {
                wanted = glm::vec3(k == 0, k == 1, k == 2);
            }
        }

        if (held(IO::Keys::Space) && !spaced) {
            stopped = !stopped;
        }
        spaced = held(IO::Keys::Space);
        if (held(IO::Keys::F) && !fed) {
            wild = !wild;
        }
        fed = held(IO::Keys::F);
        if (held(IO::Keys::R)) {
            start_over();
        }
    }

    /** Running wild, the body swells and wastes unevenly and the kinds overrun each other. */
    void restless()
    {
        const float t = now;
        const glm::vec4 asked = wild
            ? glm::vec4(form.breath * std::sin(t * 0.55F), form.waste, t * 0.7F, 1.0F)
            : glm::vec4(0.0F, 0.0F, pulse.z, 0.0F);
        const glm::vec2 swell = glm::mix(glm::vec2(pulse), glm::vec2(asked), form.ease);
        pulse = glm::vec4(swell, asked.z, asked.w);
    }

    /** Everything back as it was when the window opened. */
    void start_over()
    {
        clearing = true;
        stopped = false;
        wild = false;
        ++epoch;
        clay.clear();
        urges.assign(form.most_urges, {});
        wanted = weights = { 1.0F, 0.0F, 0.0F };
        turn = form.home_turn;
        tilt = form.home_tilt;
        away = form.home_away;
    }

    /** What the hand is saying, in words along the bottom, and what else it could say. */
    std::string words() const
    {
        const std::string mood = std::string(stopped ? "stopped   " : "")
            + (wild ? "running wild   " : "");
        if (rubbing.w > 0.0F) {
            return mood + "erasing";
        }
        if (!dwelling) {
            return mood + "right: urge   shift right: erase   space: stop   F: wild   R: again";
        }
        static const std::array<std::array<std::string_view, 2>, 4> kinds { {
            { "Z fingers", "[ Z FINGERS ]" },
            { "X crust", "[ X CRUST ]" },
            { "C plates", "[ C PLATES ]" },
            { "V die back", "[ V DIE BACK ]" },
        } };
        const auto& here = urges[urge];
        const int asks = here.lean.w;
        std::string text = mood + (asks < 0 ? "grow here" : "urging");
        if (glm::length(glm::vec3(here.lean)) > 0.0F) {
            text += ", leaning";
        }
        text += "\n";
        for (int k = 0; k < 4; ++k) {
            text += std::string(kinds[k][asks == k + 1]) + "     ";
        }
        return text;
    }

    void speak()
    {
        if (caption && words() != said) {
            said = words();
            Portal::Text::repress(caption, said);
        }
    }

    void step(const std::shared_ptr<Core::Window>& window)
    {
        now += form.step;
        ++frame;
        attend(window);
        restless();
        speak();
        weights = glm::mix(weights, wanted, form.ease);
        for (size_t i = 0; i < urges.size(); ++i) {
            if (!dwelling || i != urge) {
                urges[i].place.w *= form.fade;
            }
        }

        shape[0] = glm::vec4(weights, clay.size());
        shape[1] = glm::vec4(
            std::exchange(clearing, false) ? 1.0F : 0.0F, frame, epoch, stopped ? 1.0F : 0.0F);
        std::ranges::fill(shape.begin() + 2, shape.end(), glm::vec4(0.0F));
        std::ranges::copy(clay, shape.begin() + 2);
        for (size_t i = 0; i < urges.size(); ++i) {
            shape[2 + form.most_clay + i] = urges[i].place;
            shape[2 + form.most_clay + form.most_urges + i] = urges[i].lean;
        }
        shape[shape.size() - 2] = rubbing;
        shape.back() = pulse;
    }
};

/**
 * @brief Make and wire what draws and grows. Called from the pipeline's first cycle, on the
 * graphics thread, so no processor runs before its bindings are in place.
 */
void wire(const std::shared_ptr<Core::Window>& window, Session& session,
    const std::shared_ptr<Buffers::VolumeGridBuffer>& volume, const Kinesis::Lattice3D& lattice)
{
    auto stone = vega.mint(StructureConfig::Isosurface {
        .config = Buffers::ComputeMeshBuffer::Config {
            .source = std::filesystem::path { "sculpt.comp.spv" },
            .bounds_min = glm::vec3(-form.body_half),
            .bounds_max = glm::vec3(form.body_half),
            .resolution_x = form.mesh_cells,
            .resolution_y = form.mesh_cells,
            .resolution_z = form.mesh_cells,
        },
        .render = { .target_window = window,
            .vertex_shader = "stone.vert.spv",
            .fragment_shader = "stone.frag.spv" },
    });
    auto formula = stone->get_field_processor();
    formula->add_binding("shape", { 0, 1 });
    formula->feed("shape", [&session] { return Kakshya::DataVariant(session.shape); });

    auto rule = volume->influx("life", {}, "grow.comp.spv");
    rule->add_binding("shape", { 0, 4 });
    rule->feed("shape", [&session] { return Kakshya::DataVariant(session.shape); });

    create_processor<Buffers::AdvectProcessor>(volume, "life", "soft", "soften.comp.spv");
    create_processor<Buffers::AdvectProcessor>(volume, "soft", "body", "settle.comp.spv");

    auto growth = std::make_shared<Buffers::RaymarchBuffer>(
                      lattice,
                      [volume] { return volume->read_handle("body"); },
                      volume->get_field_bytes("body"))
        | Graphics;
    growth->setup_rendering({ .target_window = window, .fragment_shader = "growth.frag.spv" });

    const auto view = [&session] { return session.view(); };
    stone->get_render_processor()->set_view_transform_source(
        view, true, Portal::Graphics::CullMode::NONE);
    growth->get_render_processor()->set_view_transform_source(
        view, false, Portal::Graphics::CullMode::FRONT);

    constexpr glm::uvec2 size(1100, 96);
    session.said = session.words();
    session.caption = Portal::Text::press(session.said, { .render_bounds = size }) | Graphics;
    const glm::vec2 share = glm::vec2(size) / glm::vec2(1280.0F, 720.0F);
    session.caption->set_scale(share.x, share.y);
    session.caption->set_position(0.0F, -0.85F);
    session.caption->setup_rendering({ .target_window = window });

    session.stone = stone;
}

/**
 * @brief A sculpture your hand shapes, and a life on it that your hand only sways.
 *
 * Left drag adds to the body, with Shift it carves. Hold the right button somewhere to urge what
 * grows there, longer for stronger, and move while holding to lean it that way. Hold Z for
 * fingers, X for crust, C for plates, V to wither. 1, 2 and 3 choose the body underneath.
 * Shift with the right button erases. Space stops the growth and lets it go on, F lets it run
 * wild, R starts over. A and D turn, W and S come closer, Q and E tilt.
 *
 * The body is one formula, read by the mesh and by every growing cell. Buffers are made and wired
 * in the pipeline's first cycle, on the thread that runs them.
 */
void compose()
{
    auto window = create_window({ "What grows on it", 1280, 720 });
    auto& session = make_persistent<Session>();

    const Kinesis::Lattice3D lattice {
        .resolution = { form.cells, form.cells, form.cells },
        .bounds = { .min = glm::vec3(-form.half), .max = glm::vec3(form.half) },
    };
    auto volume = vega.VolumeGridBuffer(lattice);
    const auto life = volume->declare_vector("life");
    const auto soft = volume->declare_vector("soft");
    const auto body = volume->declare_vector("body");

    volume | Graphics;
    const Kinesis::VectorField empty { [](glm::vec3) { return glm::vec3(0.0F); } };
    for (const auto& field : { life, soft, body }) {
        volume->seed(field, empty);
    }

    auto pipeline = create_buffer_pipeline();
    auto stepping = Kriya::BufferOperation::modify_buffer(volume,
        [&session, window](const std::shared_ptr<Buffers::VKBuffer>&) {
            session.step(window);
            session.stone->set_dirty();
        });
    stepping.as_streaming();
    *pipeline >> std::move(stepping);

    pipeline->with_lifecycle(
        [&session, window, volume, lattice](uint32_t cycle) {
            if (cycle == 0) {
                wire(window, session, volume, lattice);
            }
        },
        nullptr);
    pipeline->execute_frame_rate();

    window->show();
}
