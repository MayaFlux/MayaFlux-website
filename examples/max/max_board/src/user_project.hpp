#pragma once

#include "horn.hpp"
#include "keep.hpp"

void settings()
{
}

/** @brief The card under a point, the last laid first. */
inline std::optional<size_t> card_at(const Board& board, glm::vec2 at, float around = 0.0F)
{
    for (size_t i = board.cards.size(); i-- > 0;) {
        const glm::vec2 in = at - board.cards[i].at + around;
        if (board.cards[i].there && glm::all(glm::greaterThanEqual(in, glm::vec2(0)))
            && glm::all(glm::lessThan(in, size.card + 2 * around))) {
            return i;
        }
    }
    return std::nullopt;
}

/** @brief A cord begun at the outlet under a point. */
inline std::optional<Cord> cord_from(const Board& board, glm::vec2 at)
{
    const auto which = card_at(board, at, size.reach);
    if (!which) {
        return std::nullopt;
    }
    const Card& card = board.cards[*which];
    if (glm::distance(at, outlet(card, {})) < size.reach * 0.6F) {
        return Cord { .from = *which };
    }
    for (size_t i = 0; i < heard_names.size(); ++i) {
        const Heard heard { static_cast<uint8_t>(i) };
        if (glm::distance(at, outlet(card, heard)) < size.reach * 0.6F) {
            return Cord { .from = *which, .heard = heard };
        }
    }
    return std::nullopt;
}

/** @brief The inlet for a property nearest a point of a card. */
inline Shaped inlet_near(const Card& card, glm::vec2 at)
{
    Shaped nearest {};
    for (size_t i = 0; i < shaped_names.size(); ++i) {
        const Shaped shapes { static_cast<uint8_t>(i) };
        if (glm::distance(at, inlet(card, shapes)) < glm::distance(at, inlet(card, nearest))) {
            nearest = shapes;
        }
    }
    return nearest;
}

inline void left_down(Board& board, glm::vec2 at)
{
    board.hand = at;
    if ((board.pulling = cord_from(board, at))) {
        return;
    }
    auto which = card_at(board, at);
    const glm::vec2 foot = at - size.scenes;
    if (!which && foot.x >= 0.0F && foot.y >= 0.0F && foot.y < size.scene) {
        which = lay(board, foot.x / scene_step(board), glm::vec2(at.x - size.card.x * 0.5F, 600), true);
    }
    if (which) {
        board.moving = which;
        board.grip = board.cards[*which].at - at;
        press(board, *which);
    }
}

inline void left_move(Board& board, glm::vec2 at)
{
    board.hand = at;
    if (board.moving) {
        board.cards[*board.moving].at = glm::clamp(at + board.grip, glm::vec2(10), size.window - size.card - glm::vec2(10, 150));
    }
}

inline void left_up(Board& board, glm::vec2 at)
{
    board.moving.reset();
    if (auto cord = std::exchange(board.pulling, std::nullopt)) {
        if (const auto to = card_at(board, at, size.reach)) {
            cord->to = *to;
            cord->shapes = inlet_near(board.cards[*to], at);
            if (!cord->heard) {
                cord->shapes = {};
            }
            connect(board, *cord);
        }
    }
}

/** @brief Pull out the cord under a point, or take the card there off the board. */
inline void right_down(Board& board, glm::vec2 at)
{
    for (const Cord& cord : board.cords) {
        const auto near = Kinesis::stroke_bounds(points_of(board, cord), size.reach * 0.6F);
        if (near(at)) {
            disconnect(board, [gone = cord](const Cord& one) { return one == gone; });
            return;
        }
    }
    if (const auto which = card_at(board, at)) {
        take_off(board, *which);
    }
}

/** @brief Lay a chunk of the sound about where it lies in the grain space. */
inline std::optional<size_t> bring(Board& board, size_t chunk)
{
    const auto spot = board.grains->spot(chunk).value_or(glm::vec3(0.0F));
    const glm::vec2 at = (glm::vec2(spot.x, -spot.y) * 0.42F + 0.5F) * size.window - size.card * 0.5F;
    return lay(board, chunk, glm::clamp(at, glm::vec2(10), size.window - size.card - glm::vec2(10, 150)));
}

/** @brief What is taken in another window comes to the board. */
inline void bring_in(Board& board)
{
    // In the grain space, which sounds it there
    auto picked = board.grains->selected();
    if (picked != board.picked && picked.size() <= 6) {
        for (const size_t chunk : picked) {
            bring(board, chunk);
        }
    }
    board.picked = std::move(picked);

    // In Voiced, and it starts here
    const auto taken = taken_chunk(board);
    if (taken && taken != board.lit) {
        board.lit = taken;
        if (board.sound->grain_taken->first != board.chunks.grains || !std::ranges::contains(board.picked, *taken)) {
            if (const auto which = bring(board, *taken)) {
                press(board, *which);
            }
        }
    }
}

/** @brief Something to begin with: a round of five, and a second round of what they pass to each other. */
inline void begin_with(Board& board)
{
    constexpr size_t count = 5;
    const auto& all = board.chunks.all;
    if (all.size() < count) {
        return;
    }
    for (size_t i = 0; i < count; ++i) {
        const auto from = all.begin() + all.size() * i / count;
        const auto to = all.begin() + all.size() * (i + 1) / count;
        const auto loudest = std::ranges::max_element(from, to, {}, [](const Chunk& chunk) {
            return chunk.values[std::to_underlying(Heard::LOUD)];
        });
        const float turn = glm::two_pi<float>() * i / count - 2.4F;
        lay(board, loudest - all.begin(), glm::vec2(646, 360) + glm::vec2(480, 270) * glm::vec2(std::cos(turn), std::sin(turn)));
    }
    for (size_t i = 0; i < count; ++i) {
        connect(board, { .from = i, .to = (i + 1) % count });
    }
    connect(board, { .from = 0, .to = 2, .heard = Heard::BRIGHT, .shapes = Shaped::SPEED });
    connect(board, { .from = 2, .to = 4, .heard = Heard::LONG, .shapes = Shaped::SHARE });
    connect(board, { .from = 4, .to = 1, .heard = Heard::LONG, .shapes = Shaped::SPEED });
    connect(board, { .from = 1, .to = 3, .heard = Heard::HIGH, .shapes = Shaped::PLACE });
    connect(board, { .from = 1, .to = 0, .heard = Heard::BRIGHT, .shapes = Shaped::SPEED });
}

/** @brief The film is whole: cut it up, and put two of its stretches in among the sounds. */
inline void begin_film(Board& board)
{
    board.scenes = cut_up(*board.film, board.sound->rate);
    const auto& all = board.scenes.all;
    if (all.size() < 2 || board.cards.size() < 5) {
        return;
    }
    const auto liveliest = [&](size_t from, size_t to) {
        const auto found = std::ranges::max_element(all.begin() + from, all.begin() + to, {}, [](const Chunk& chunk) { return chunk.values[0]; });
        return found - all.begin();
    };
    const auto one = lay(board, liveliest(0, all.size() / 2), { 440, 300 }, true);
    const auto two = lay(board, liveliest(all.size() / 2, all.size()), { 770, 380 }, true);

    connect(board, { .from = 0, .to = *one });
    connect(board, { .from = 3, .to = *two });
    connect(board, { .from = 0, .to = *one, .heard = Heard::LOUD, .shapes = Shaped::LEVEL });
    connect(board, { .from = 1, .to = *one, .heard = Heard::BRIGHT, .shapes = Shaped::PLACE });
    connect(board, { .from = 4, .to = *two, .heard = Heard::HIGH, .shapes = Shaped::SPEED });
    connect(board, { .from = *one, .to = 3, .heard = Heard::LOUD, .shapes = Shaped::SPEED });
    connect(board, { .from = *two, .to = 2, .heard = Heard::BRIGHT, .shapes = Shaped::LEVEL });
}

/** @brief The board as one element: what is drawn, and what hands do to it. */
inline Forma::Geometry::Form<float> board_form(const std::shared_ptr<Board>& board)
{
    const auto draw = [board](float, std::vector<uint8_t>& out, Forma::Element& element) {
        Verts verts;
        draw_board(verts, *board);
        Forma::Geometry::write_verts(out, verts);
        element.contains = [](glm::vec2) { return true; };
    };
    const auto wire = [board](Forma::Context& pointer, uint32_t id, const auto&) {
        const auto to = [board](void (*act)(Board&, glm::vec2)) {
            return [board, act](uint32_t, glm::vec2 at) { act(*board, to_pixel(at)); };
        };
        pointer.subscribe_drag(id, IO::MouseButtons::Left, to(left_move), to(left_down), to(left_up));
        pointer.on_press(id, IO::MouseButtons::Right, to(right_down));
        pointer.on_move(id, [board](uint32_t, glm::vec2 at) { board->hand = to_pixel(at); });
    };
    return { draw, Portal::Graphics::PrimitiveTopology::TRIANGLE_LIST, 0, wire };
}

/** The names of the ports, which stand beside the card under the hand. */
struct Names {
    std::vector<uint32_t> heard;
    std::vector<uint32_t> seen;
    std::vector<uint32_t> shaped;
    glm::vec2 at { -1, -1 };
};

inline Kinesis::AABB2D text_box(glm::vec2 at, glm::vec2 wide)
{
    return { .min = to_ndc({ at.x, at.y + wide.y }), .max = to_ndc({ at.x + wide.x, at.y }) };
}

inline Names write_names(Forma::Surface& surface)
{
    Names names;
    const auto add = [&](const char* name) {
        return Forma::readout(surface, text_box({ -400, 0 }, { 100, 18 }),
            std::make_shared<Forma::MappedState<float>>(), [name](float) { return std::string(name); });
    };
    for (const char* name : heard_names) {
        names.heard.push_back(add(name));
    }
    for (const char* name : seen_names) {
        names.seen.push_back(add(name));
    }
    for (const char* name : shaped_names) {
        names.shaped.push_back(add(name));
    }
    return names;
}

inline void place_names(Forma::Surface& surface, Names& names, const Board& board)
{
    const auto which = card_at(board, board.hand, size.reach);
    const glm::vec2 at = which ? board.cards[*which].at : glm::vec2(-600, 0);
    if (at == names.at) {
        return;
    }
    names.at = at;
    for (size_t i = 0; i < names.heard.size(); ++i) {
        const glm::vec2 beside = at + glm::vec2(size.card.x + 12, 19 + i * 16);
        const glm::vec2 away(-600, 0);
        const bool film = which && board.cards[*which].film;
        surface.reposition(names.heard[i], text_box(film ? away : beside, { 100, 18 }));
        surface.reposition(names.seen[i], text_box(film ? beside : away, { 100, 18 }));
    }
    for (size_t i = 0; i < names.shaped.size(); ++i) {
        surface.reposition(names.shaped[i], text_box(at + glm::vec2(-86, 19 + i * 16), { 100, 18 }));
    }
}

/** @brief A surface whose elements can show moments of the film. */
inline std::shared_ptr<Buffers::FormaBuffer> film_buffer(Forma::Surface& surface, const Film& film)
{
    return Forma::create_buffer(surface.render_config({
        .fragment_shader = "moment.frag.spv",
        .additional_textures = { { .name = "film", .image = film.moments->get_texture() } },
    }));
}

/** @brief Open the window where the film is seen. */
inline std::pair<std::shared_ptr<Core::Window>, std::shared_ptr<Forma::MappedState<float>>> open_screen(const std::shared_ptr<Board>& board)
{
    const uint32_t wide = size.screen.x;
    const uint32_t tall = size.screen.y;
    auto window = create_window({ "Film", wide, tall });
    auto surface = Forma::create_surface({ .window = window, .name = "film" });
    const auto draw = [board](float, std::vector<uint8_t>& out, Forma::Element&) {
        Verts verts(3, { .position = glm::vec3(-2.0F), .color = glm::vec4(0.0F), .scalar = 0.0F });
        draw_screen(verts, *board);
        Forma::Geometry::write_verts(out, verts);
    };
    const Forma::Geometry::Form<float> form { draw, Portal::Graphics::PrimitiveTopology::TRIANGLE_LIST, 0, {} };
    return { window, Forma::create<float>(surface, film_buffer(surface, *board->film), form, 0.0F).state };
}

/** @brief Load a recording, cut it up, and open it in Voiced and in a space of its own. */
inline Recording open_recording(const std::shared_ptr<Voiced::VoicedWorkflow>& voiced, const std::shared_ptr<Kakshya::DynamicSoundStream>& stream, const std::string& name)
{
    Recording made;
    made.chunks = cut_up(stream);
    made.sound = voiced->add(stream, name);
    made.sound->grains.emplace_back("chunks", made.chunks.grains);
    make_voices(made);
    made.grains = std::make_shared<Granular::GrainView>(get_scheduler(), get_buffer_manager(), made.sound,
        [voiced](std::shared_ptr<Kakshya::DynamicSoundStream> rendered, std::string called) {
            voiced->add(std::move(rendered), std::move(called));
        }, "Grains of the " + name);
    made.grains->use(made.chunks.grains);
    return made;
}

/**
 * @brief A flow chart whose boxes are pieces of a sound and of a film.
 *
 * The recording is cut where it is quietest, and every piece is measured. In
 * the grain space each is a point: take one there and it lies on the board. At
 * its right is what is heard in it, and at its left what can be shaped.
 *
 * A white cord passes the sound: when this one is over, that one goes on. A
 * coloured cord passes a property: how bright this one was is how fast that one
 * plays. A piece passes on how it really sounded, so a round changes as it goes.
 *
 * The film is cut where it is stillest, and its stretches lie along the foot: press
 * one and it lies on the board. It has the same ports. How much it moves is where
 * a sound has how loud it is, and any cord goes from one to the other.
 *
 * Press A over a sound to ask what else is like it. The answer is a list of chunks
 * too, so it is a strip in Voiced, and a round on the board from the most alike
 * to the least. Any of them can be asked about in turn.
 *
 * Press R to take the recording out and put another in. The cards and the cords stay,
 * and every card finds the chunk that stands where its own did.
 *
 * Press K to keep the board as it is, and a number to go to one that was kept, over
 * whichever recording is in. What is kept has no sound in it: boards/1.json can be read.
 *
 * Press a card to start there. Drag from a port to another card for a cord, drag
 * a card to move it. Right press pulls out a cord, or takes a card away. Space
 * stops everything.
 */
void compose()
{
    const std::string given = "data/sound/jabberwocky.wav";
    const uint64_t longest = 45 * Config::get_sample_rate();
    const auto stream = std::filesystem::exists(given)
        ? get_io_manager()->load_audio_bounded(given, longest, true)
        : choose_audio_bounded(longest, true);
    if (!stream) {
        return;
    }

    auto board = store(std::make_shared<Board>());
    board->voiced = std::make_shared<Voiced::VoicedWorkflow>(get_scheduler(), get_buffer_manager(),
        Voiced::VoicedOptions { .io = get_io_manager() });
    static_cast<Recording&>(*board) = open_recording(board->voiced, stream, "poem");
    board->other = open_recording(board->voiced, blow_horn(), "horn");
    board->voiced->activate(board->sound);
    board->voiced->show();
    board->film = open_film("data/films/ella-lola.webm");
    if (!board->film) {
        MF_ERROR(Journal::Component::USER, Journal::Context::Init, "This needs its film, data/films/ella-lola.webm");
        return;
    }
    begin_with(*board);

    const uint32_t wide = size.window.x;
    const uint32_t tall = size.window.y;
    auto window = create_window({ "Board", wide, tall });
    auto surface = Forma::create_surface({ .window = window, .name = "board" });
    const auto state = Forma::create<float>(surface, film_buffer(surface, *board->film), board_form(board), 0.0F).state;
    const auto [screen, shown] = open_screen(board);
    Forma::readout(surface, text_box({ 20, 850 }, { 1460, 34 }), std::make_shared<Forma::MappedState<float>>(),
        [](float) {
            return std::string("press a card to start   drag from a port   white: go on   "
                               "colour: a property   right press: pull out   A: what is like it?   R: other recording   K: keep   1 to 9: go to   Space: stop");
        });
    auto names = std::make_shared<Names>(write_names(surface));

    surface.each_frame("board", [board, state, shown, names, surface]() mutable {
        if (take_in(*board->film)) {
            begin_film(*board);
        }
        bring_in(*board);
        go_on(*board);
        place_names(surface, *names, *board);
        state->write(0.0F);
        shown->write(0.0F);
    });
    on_key_pressed(window, IO::Keys::Space, [board] { silence(*board); });
    on_key_pressed(window, IO::Keys::K, [board] { keep_board(*board); });
    for (size_t number = 1; number <= 9; ++number) {
        on_key_pressed(window, static_cast<IO::Keys>(std::to_underlying(IO::Keys::N0) + number), [board, number] { go_to(*board, number); });
    }
    on_key_pressed(window, IO::Keys::R, [board] { swap_recording(*board); });
    on_key_pressed(window, IO::Keys::A, [board] {
        if (const auto which = card_at(*board, board->hand); which && !board->cards[*which].film) {
            ask(*board, board->cards[*which].chunk);
        }
    });
    window->show();
    screen->show();
}
