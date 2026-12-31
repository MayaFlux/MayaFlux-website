#pragma once

#include "MayaFlux/Portal/System/Dialog/Chooser.hpp"

#include "picture.hpp"

void settings()
{
}

/** @brief Which of the row lies under a point. */
inline std::optional<size_t> under(const Bench& bench, glm::vec2 pixel)
{
    for (size_t i = 0; i < bench.row.size(); ++i) {
        if (cell(i, bench.row.size()).has(pixel)) {
            return i;
        }
    }
    return std::nullopt;
}

inline glm::vec2 on_picture(glm::vec2 pixel)
{
    return glm::clamp((pixel - place.picture.at) / place.picture.size, glm::vec2(0), glm::vec2(1));
}

/** @brief The left hand button: take a find and carry it, or go somewhere in time. */
inline void left_down(Bench& bench, glm::vec2 pixel)
{
    bench.hand = pixel;
    if (const auto which = under(bench, pixel)) {
        bench.carried = bench.row[*which];
        take(bench, *bench.carried);
        bench.onward = false;
        hear(bench, *which);
        return;
    }
    if (pixel.y >= place.strip.at.y && pixel.x <= place.strip.at.x + place.strip.size.x) {
        hush(bench);
        bench.voiced->stop();
        bench.voiced->select(0, 0);
        bench.scrubbing = true;
        bench.sound()->position = frame_of(bench, pixel.x);
    }
}

inline void left_move(Bench& bench, glm::vec2 pixel)
{
    bench.hand = pixel;
    if (bench.scrubbing) {
        bench.sound()->position = frame_of(bench, pixel.x);
    }
}

inline void left_up(Bench& bench, glm::vec2 pixel)
{
    bench.scrubbing = false;
    const auto carried = std::exchange(bench.carried, std::nullopt);
    const auto to = under(bench, pixel);
    if (!carried || !to || bench.row[*to] == *carried) {
        return;
    }
    const auto from = std::ranges::find(bench.row, *carried);
    if (from == bench.row.end()) {
        return;
    }
    hush(bench);
    bench.row.erase(from);
    bench.row.insert(bench.row.begin() + *to, *carried);
    settle(bench.row);
}

/** @brief The right button: draw round something while the film runs, or pull out a stretch. */
inline void right_down(Bench& bench, glm::vec2 pixel)
{
    bench.hand = pixel;
    if (place.picture.has(pixel)) {
        bench.line_from = frame_now(bench);
        hush(bench);
        bench.voiced->select(0, 0);
        bench.sound()->position = bench.line_from;
        bench.voiced->play();
        bench.line = { on_picture(pixel) };
    } else if (pixel.y >= place.strip.at.y) {
        bench.stretch_from = frame_of(bench, pixel.x);
    }
}

inline void right_move(Bench& bench, glm::vec2 pixel)
{
    bench.hand = pixel;
    if (!bench.line.empty()) {
        bench.line.push_back(on_picture(pixel));
    }
}

inline void right_up(Bench& bench, glm::vec2 pixel)
{
    if (!bench.line.empty()) {
        const uint64_t to = frame_now(bench);
        bench.voiced->stop();
        if (auto outline = ring_of(std::exchange(bench.line, {}))) {
            mark(bench, bench.line_from, to, std::move(outline));
        }
    }
    if (const auto from = std::exchange(bench.stretch_from, std::nullopt)) {
        const uint64_t to = frame_of(bench, pixel.x);
        mark(bench, std::min(*from, to), std::max(*from, to));
    }
}

/** @brief All of the window as one element: what is drawn and what hands do to it. */
inline Forma::Geometry::Form<float> bench_form(const std::shared_ptr<Bench>& bench)
{
    const auto draw = [bench](float, std::vector<uint8_t>& out, Forma::Element& element) {
        Verts verts;
        box(verts, { {}, place.window }, ink.paper);
        if (bench->film->held() > 0) {
            draw_picture(verts, *bench);
            draw_strip(verts, *bench);
            draw_row(verts, *bench);
        }
        Forma::Geometry::write_verts(out, verts);
        element.contains = [](glm::vec2) { return true; };
    };

    const auto wire = [bench](Forma::Context& pointer, uint32_t id, const auto&) {
        using Act = void (*)(Bench&, glm::vec2);
        const auto to = [bench](Act act) {
            return [bench, act](uint32_t, glm::vec2 at) { act(*bench, to_pixel(at)); };
        };
        pointer.subscribe_drag(id, IO::MouseButtons::Left, to(left_move), to(left_down), to(left_up));
        pointer.subscribe_drag(id, IO::MouseButtons::Right, to(right_move), to(right_down), to(right_up));
    };

    return { draw, Portal::Graphics::PrimitiveTopology::TRIANGLE_LIST, 0, wire };
}

/** @brief Each frame: take in more film, see what was found, and go on to the next in the row. */
inline void tick(Bench& bench)
{
    ++bench.ticks;
    if (take_in(*bench.film)) {
        show_movement(bench);
    }
    if (bench.arriving && std::ranges::contains(bench.voiced->sources(), bench.arriving)) {
        hush(bench);
        bench.voiced->stop();
        bench.voiced->activate(std::exchange(bench.arriving, nullptr));
    }
    bench.row = finds_in(bench.sound());

    if (bench.heard && ++bench.heard_for > 6 && !bench.players.front()->slice(0).active) {
        const size_t next = *bench.heard + 1;
        bench.heard.reset();
        if (bench.onward && next < bench.row.size()) {
            hear(bench, next);
        } else {
            bench.onward = false;
        }
    }
}

inline void bind_keys(const std::shared_ptr<Core::Window>& window, const std::shared_ptr<Bench>& bench)
{
    const auto on = [&](IO::Keys key, std::function<void(Bench&)> act) {
        on_key_pressed(window, key, [bench, act = std::move(act)] { act(*bench); });
    };

    on(IO::Keys::Space, [](Bench& b) {
        const bool sounding = b.heard || b.voiced->playing();
        hush(b);
        sounding ? b.voiced->stop() : b.voiced->play();
    });
    on(IO::Keys::Enter, [](Bench& b) {
        hear(b, 0);
        b.onward = true;
    });
    on(IO::Keys::F, [](Bench& b) {
        if (b.sound() != b.first) {
            return;
        }
        for (const auto& [from, to] : where_it_moves(*b.film, b.first->rate)) {
            mark(b, from, to);
        }
    });
    on(IO::Keys::K, [](Bench& b) { put_together(b); });
    on(IO::Keys::Delete, [](Bench& b) {
        hush(b);
        b.voiced->erase();
    });
    on(IO::Keys::N1, [](Bench& b) {
        order_by(b, [](const Find& one) { return 1.0 * one.span().first; });
    });
    on(IO::Keys::N2, [](Bench& b) {
        order_by(b, [&b](const Find& one) { return loudness(b, one); });
    });
    on(IO::Keys::N3, [](Bench& b) {
        order_by(b, [&b](const Find& one) { return movement(b, one); });
    });
}

/**
 * @brief A film and its sound, open in two windows that share one list of finds.
 *
 * Voiced has the sound. The film window shows the picture wherever Voiced is,
 * the film along its length, and every find as a small running picture.
 *
 * Right drag round something in the picture and the film runs while you draw:
 * where you drew is its outline and as long as you drew is its length. Right
 * drag on the strip pulls out a stretch. A mark made in Voiced is there too, and
 * so is whatever its operations find. F marks where the picture moves.
 *
 * Press a find to hear it, drag it to another place in the row. 1, 2 and 3 order
 * the row by time, loudness and movement. Enter plays the row, K puts it
 * together as a new sound with its film, Space plays and stops, Delete removes.
 */
void compose()
{
    const std::string path = [] {
        const std::string given = "data/films/take.mp4";
        if (std::filesystem::exists(given)) {
            return given;
        }
        return Portal::System::Dialog::open_file<std::string>(
            [](const std::filesystem::path& chosen) { return chosen.string(); },
            [](Core::SystemDialogError) { },
            { { .name = "Films with sound", .extensions = { "mp4", "mkv", "mov", "webm" } } });
    }();
    if (path.empty()) {
        return;
    }

    auto bench = store(std::make_shared<Bench>());
    bench->film = open_film(path);
    const uint64_t most = keep.seconds * Config::get_sample_rate();
    const auto stream = get_io_manager()->load_audio_bounded(path, most, true);
    if (!bench->film || !stream) {
        MF_ERROR(Journal::Component::USER, Journal::Context::Init, "This needs a film with sound");
        return;
    }

    bench->voiced = std::make_shared<Yantra::Voiced::VoicedWorkflow>(get_scheduler(),
        get_buffer_manager(), Yantra::Voiced::VoicedOptions { .io = get_io_manager() });
    bench->first = bench->voiced->add(stream, "film");
    bench->voiced->set_editing(bench->first, true);
    bench->voiced->show();

    const uint32_t wide = place.window.x;
    const uint32_t tall = place.window.y;
    auto window = create_window({ "Bench", wide, tall });
    auto surface = Forma::create_surface({ .window = window, .name = "bench" });
    const auto drawn = Forma::create_buffer(surface.render_config({
        .fragment_shader = "moment.frag.spv",
        .additional_textures = { { .name = "film", .image = bench->film->moments->get_texture() } },
    }));
    const auto state = Forma::create<float>(surface, drawn, bench_form(bench), 0.0F).state;

    const Box foot { { 20, 832 }, { 1560, 48 } };
    Forma::readout(surface, { .min = to_ndc({ foot.at.x, foot.at.y + foot.size.y }), .max = to_ndc({ foot.at.x + foot.size.x, foot.at.y }) },
        std::make_shared<Forma::MappedState<float>>(), [](float) {
            return std::string("right drag on the picture or the strip marks   F finds movement   "
                               "1 time  2 loudness  3 movement   Enter plays the row   K puts it together");
        });

    surface.each_frame("bench", [bench, state] {
        tick(*bench);
        state->write(0.0F);
    });
    bind_keys(window, bench);
    window->show();
}
