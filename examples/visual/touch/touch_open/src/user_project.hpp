#include "MayaFlux/Kinesis/Geometry2D.hpp"
#include "MayaFlux/MayaFlux.hpp"

void settings()
{
}

namespace {

namespace Forma = MayaFlux::Portal::Forma;

constexpr size_t parts = 6;
/** @brief The window and what each part is called and coloured. */
constexpr struct {
    glm::vec2 half_window { 16.0F / 9.0F, 1.0F }; ///< Lengths count its height as one
    /** The colour of each part, as join.frag holds them. */
    std::array<glm::vec3, parts> hues {
    glm::vec3(0.98F, 0.72F, 0.25F), glm::vec3(0.93F, 0.38F, 0.45F),
    glm::vec3(0.66F, 0.55F, 0.98F), glm::vec3(0.30F, 0.78F, 0.95F),
    glm::vec3(0.95F, 0.92F, 0.84F), glm::vec3(0.45F, 0.90F, 0.55F)
};
    std::array<std::string_view, parts> words {
    "later to the right", "twisted", "folded into petals",
    "rippled", "printed in two inks", "only what moved"
};
} board;

/** The film as it is kept for join.frag to look back into. */
constexpr struct {
    uint32_t width = 1920;
    uint32_t height = 1080;
    uint32_t moments = 24; ///< Moments join.frag can reach
    double moment_gap = 0.1; ///< Seconds from one moment to the next
    uint32_t kept = 150; ///< Frames held on the graphics card, two and a half seconds
} reel;

/** How parts meet and tear. Lengths count half the window's height as one. */
constexpr struct {
    float radius = 0.27F; ///< join.frag holds radius, rest and snap too
    float rest = 0.42F;
    float snap = 0.78F; ///< A join stretched past this tears
    float meet = 0.50F; ///< Centres this close join
    float draw_in = 0.09F; ///< Share of a join's stretch taken up each frame
    float make_room = 0.04F;
} feel;

/** The frame and the row of parts along its foot. */
constexpr struct {
    float grab = 0.10F; ///< How near a part in the row is taken
    float inset = 0.13F;
    float step = 0.20F;
    float least_frame = 0.3F; ///< A smaller drag on the film draws nothing
} rail;

/** The dots that stand for the parts, and the line through the row. */
constexpr struct {
    float dot = 0.022F;
    float dot_lit = 0.04F;
    float rim = 0.01F;
    float token = 0.075F;
    float token_lit = 0.09F;
    float token_rim = 0.015F;
    float line = 6.0F; ///< Pixels
    uint32_t round = 24; ///< Sides of a dot
} look;

struct Table {
    std::array<glm::vec2, parts> at { {
        { -1.4F, 0.56F }, { -1.4F, 0.0F }, { -1.4F, -0.56F },
        { 1.4F, 0.56F }, { 1.4F, 0.0F }, { 1.4F, -0.56F },
    } };
    std::array<size_t, parts> order { 0, 1, 2, 3, 4, 5 }; ///< Joined parts work in this order
    std::vector<std::pair<size_t, size_t>> joins;
    std::vector<size_t> docked; ///< Parts applied to the frame, left to right
    Kinesis::AABB2D frame { .min = { -0.85F, -0.6F }, .max = { 0.85F, 0.6F } };
    std::optional<size_t> held;
    std::optional<size_t> under;
    glm::vec2 grip {};
    glm::vec2 corner {};
    float clock {};
    bool whole {};
};

/** A part's dot as it is drawn and grabbed. */
struct Dot {
    glm::vec2 at {};
    float outer {};
    float inner {};
    float reach {}; ///< How near the pointer takes it
};

/** @brief The part in hand, or else the one under the pointer. */
std::optional<size_t> marked(const Table& table)
{
    return table.held ? table.held : table.under;
}

/** @brief The distance between neighbours in a row of so many. */
float row_spacing(const Table& table, size_t count)
{
    const float room = table.frame.width() - 2.0F * rail.inset;
    const float gaps = std::max<size_t>(count, 2) - 1;
    return std::min(rail.step, room / gaps);
}

/** @brief Where the k-th part of the frame's row sits. */
glm::vec2 token_at(const Table& table, size_t k)
{
    const float x = table.frame.min.x + rail.inset + row_spacing(table, table.docked.size()) * k;
    return { x, table.frame.min.y + rail.inset };
}

/** @brief Where part i's dot is: in the frame's row, or on the table. */
glm::vec2 spot(const Table& table, size_t i)
{
    const auto found = std::ranges::find(table.docked, i);
    return found == table.docked.end() ? table.at[i]
                                       : token_at(table, found - table.docked.begin());
}

/** @brief For each part, the lowest numbered part of the body it belongs to. */
std::array<size_t, parts> bodies(const Table& table)
{
    std::array<size_t, parts> body {};
    std::iota(body.begin(), body.end(), size_t { 0 });
    for (size_t pass = 0; pass < parts; ++pass) {
        for (const auto& [a, b] : table.joins) {
            body[a] = body[b] = std::min(body[a], body[b]);
        }
    }
    return body;
}

/** @brief Every part of the body that part i is in, in their order. */
std::vector<size_t> carried(const Table& table, size_t i)
{
    const auto body = bodies(table);
    return table.order
        | std::views::filter([&body, i](size_t j) { return body[j] == body[i]; })
        | std::ranges::to<std::vector>();
}

/** @brief The place in the row, grown by one, that is nearest x. */
size_t place_in_row(const Table& table, float x)
{
    const float spacing = row_spacing(table, table.docked.size() + 1);
    const float nearest = std::round((x - table.frame.min.x - rail.inset) / spacing);
    const float last = table.docked.size();
    return std::clamp(nearest, 0.0F, last);
}

/** @brief What the frame shows: its row, and whatever is being held over it. */
std::vector<size_t> chain_of(const Table& table)
{
    auto chain = table.docked;
    if (table.held && table.frame.contains(table.at[*table.held])) {
        const auto more = carried(table, *table.held);
        const auto at = chain.begin() + place_in_row(table, table.at[*table.held].x);
        chain.insert(at, more.begin(), more.end());
    }
    return chain;
}

/** @brief Take a part in hand, out of the frame's row if it was there. */
void pick_up(Table& table, size_t i, glm::vec2 point)
{
    table.held = i;
    if (std::ranges::contains(table.docked, i)) {
        std::erase(table.docked, i);
        table.at[i] = point;
    }
    table.grip = table.at[i] - point;
}

/** @brief Let go. Over the frame, the whole body goes into its row. */
void drop(Table& table)
{
    if (!table.held) {
        return;
    }
    const size_t i = *table.held;
    table.held.reset();
    if (!table.frame.contains(table.at[i])) {
        return;
    }
    const auto members = carried(table, i);
    std::erase_if(table.joins, [&members](const auto& joint) {
        return std::ranges::contains(members, joint.first);
    });
    const auto at = table.docked.begin() + place_in_row(table, table.at[i].x);
    table.docked.insert(at, members.begin(), members.end());
}

/** @brief Join two bodies. The one in the hand goes to the end of the order. */
void join(Table& table, size_t a, size_t b)
{
    const auto body = bodies(table);
    const bool a_held = table.held && body[*table.held] == body[a];
    const size_t brought = a_held ? body[a] : body[b];
    std::ranges::stable_partition(table.order, [&](size_t i) { return body[i] != brought; });
    table.joins.emplace_back(a, b);
}

/** @brief Move a part, unless it is the one in the hand. */
void nudge(Table& table, size_t i, glm::vec2 by)
{
    if (table.held != i) {
        table.at[i] += by;
    }
}

/** @brief Tear the joins stretched too far and draw in the ones that hold. */
void pull(Table& table)
{
    std::erase_if(table.joins, [&table](const auto& joint) {
        return glm::distance(table.at[joint.first], table.at[joint.second]) > feel.snap;
    });

    for (const auto& [a, b] : table.joins) {
        const glm::vec2 apart = table.at[b] - table.at[a];
        const float length = glm::length(apart);
        if (length <= feel.rest) {
            continue;
        }
        const float share = table.held == a || table.held == b ? 1.0F : 0.5F;
        const glm::vec2 taken = apart * (share * feel.draw_in * (length - feel.rest) / length);
        nudge(table, a, taken);
        nudge(table, b, -taken);
    }
}

/** @brief Join the bodies that have met, and keep the parts of one body apart. */
void meet(Table& table)
{
    auto body = bodies(table);
    for (size_t i = 0; i < parts; ++i) {
        for (size_t j = i + 1; j < parts; ++j) {
            if (std::ranges::contains(table.docked, i) || std::ranges::contains(table.docked, j)) {
                continue;
            }
            const glm::vec2 apart = table.at[j] - table.at[i];
            const float length = glm::length(apart);
            if (body[i] != body[j]) {
                if (length < feel.meet) {
                    join(table, i, j);
                    body = bodies(table);
                }
            } else if (length < feel.rest && length > 0.001F) {
                const glm::vec2 give = apart * (feel.make_room * (feel.rest - length) / length);
                nudge(table, i, -give);
                nudge(table, j, give);
            }
        }
    }
}

/** @brief One frame of the parts' own movement, kept inside the window. */
void advance(Table& table)
{
    table.clock += 1.0F / 60.0F;
    pull(table);
    meet(table);

    const glm::vec2 reach = board.half_window - feel.radius;
    for (auto& at : table.at) {
        at = glm::clamp(at, -reach, reach);
    }
}

/** @brief A chain as one number, its first step in the lowest place. */
float coded(std::span<const size_t> chain)
{
    float code = 0.0F;
    for (const size_t i : chain | std::views::reverse) {
        code = code * (parts + 1) + i + 1;
    }
    return code;
}

/** @brief The words for a number coded() made. */
std::string spoken(float code)
{
    std::string said;
    for (uint32_t left = code; left > 0; left /= parts + 1) {
        if (!said.empty()) {
            said += ", then ";
        }
        said += board.words[left % (parts + 1) - 1];
    }
    return said;
}

/** @brief The table as join.frag reads it: frame, clock, the parts in order, the joins. */
std::vector<glm::vec4> pack(const Table& table)
{
    const auto body = bodies(table);
    const auto whole = Kinesis::AABB2D::from_ndc({}, board.half_window);
    const auto& frame = table.whole ? whole : table.frame;
    const float joined = table.whole ? 0.0F : table.joins.size();

    std::vector<glm::vec4> shown {
        glm::vec4(frame.min, frame.max),
        glm::vec4(coded(chain_of(table)), joined, table.clock, 0.0F),
    };

    std::array<size_t, parts> place {};
    for (size_t k = 0; k < parts; ++k) {
        const size_t i = table.order[k];
        place[i] = k;
        float in_body = -1.0F;
        if (!table.whole && !std::ranges::contains(table.docked, i)) {
            in_body = body[i];
        }
        shown.emplace_back(table.at[i], i, in_body);
    }

    if (!table.whole) {
        for (const auto& [a, b] : table.joins) {
            shown.emplace_back(place[a], place[b], 0.0F, 0.0F);
        }
    }
    return shown;
}

/** @brief The ringed dot that stands for part i, on the table or in the frame's row. */
Dot dot_of(const Table& table, size_t i)
{
    if (table.whole) {
        return {};
    }
    const bool lit = marked(table) == i;
    Dot dot { .at = spot(table, i), .inner = lit ? look.dot_lit : look.dot, .reach = feel.radius };
    dot.outer = dot.inner + look.rim;
    if (std::ranges::contains(table.docked, i)) {
        dot.outer = lit ? look.token_lit : look.token;
        dot.inner = dot.outer - look.token_rim;
        dot.reach = rail.grab;
    }
    return dot;
}

/** @brief The places the line through the frame's row joins. */
std::vector<glm::vec2> row_of(const Table& table)
{
    std::vector<glm::vec2> places;
    for (size_t k = 0; k < table.docked.size(); ++k) {
        places.push_back(token_at(table, k));
    }
    if (table.whole || places.size() < 2) {
        places.assign(2, glm::vec2(-9.0F));
    }
    return places;
}

/** @brief A colour written as it should look, as a vertex takes it. */
glm::vec4 vertex_colour(glm::vec3 colour)
{
    return { Kinesis::srgb_to_linear(colour), 1.0F };
}

/** @brief A part's dot, drawn, taken hold of and let go as one element. */
Forma::Geometry::Form<Dot> dot_form(const std::shared_ptr<Table>& table, size_t i)
{
    const auto draw = [rim = vertex_colour(glm::vec3(0.02F)), hue = vertex_colour(board.hues[i])](
                          const Dot& dot, std::vector<uint8_t>& out, Forma::Element& element) {
        auto verts = Kinesis::filled_circle(dot.at, dot.outer, look.round, rim);
        const auto core = Kinesis::filled_circle(dot.at, dot.inner, look.round, hue);
        verts.insert(verts.end(), core.begin(), core.end());
        Forma::Geometry::write_verts(out, Kakshya::to_mesh_vertices(verts, { 0.0F, 0.0F }));
        element.contains = Kinesis::circular_bounds(dot.at, dot.reach);
    };
    const auto wire = [table, i](Forma::Context& pointer, uint32_t id, const auto&) {
        pointer.subscribe_drag(id, IO::MouseButtons::Left,
            [table, i](uint32_t, glm::vec2 at) { table->at[i] = at + table->grip; },
            [table, i](uint32_t, glm::vec2 at) { pick_up(*table, i, at); },
            [table](uint32_t, glm::vec2) { drop(*table); });
        pointer.on_enter(id, [table, i](uint32_t) { table->under = i; });
        pointer.on_leave(id, [table](uint32_t) { table->under.reset(); });
    };
    return { draw, Portal::Graphics::PrimitiveTopology::TRIANGLE_LIST, 0, wire };
}

/** @brief The row's line, on an element that also takes drags over the bare film. */
Forma::Geometry::Form<std::vector<glm::vec2>> row_form(const std::shared_ptr<Table>& table)
{
    const auto draw = [table, grey = vertex_colour(glm::vec3(0.9F))](
                          const std::vector<glm::vec2>& places, std::vector<uint8_t>& out,
                          Forma::Element& element) {
        Forma::Geometry::write_verts(out, Kinesis::polyline(places, grey, look.line));
        element.contains = [table](glm::vec2) { return !table->whole; };
    };
    const auto stretch = [table](uint32_t, glm::vec2 to) {
        const Kinesis::AABB2D drawn {
            .min = glm::min(table->corner, to), .max = glm::max(table->corner, to)
        };
        if (drawn.width() > rail.least_frame && drawn.height() > rail.least_frame) {
            table->frame = drawn;
        }
    };
    const auto wire = [table, stretch](Forma::Context& pointer, uint32_t id, const auto&) {
        pointer.subscribe_drag(id, IO::MouseButtons::Left, stretch,
            [table](uint32_t, glm::vec2 at) { table->corner = at; });
    };
    return { draw, Portal::Graphics::PrimitiveTopology::LINE_LIST, 0, wire };
}

/** @brief Write a readout's state only when it differs, so its text is drawn only then. */
void hold_at(Forma::MappedState<float>& state, float value)
{
    if (state.value != value) {
        state.write(value);
    }
}

/** The states behind everything drawn over the film. Writing one draws it again. */
struct Views {
    std::shared_ptr<Forma::MappedState<std::vector<glm::vec2>>> row;
    std::array<std::shared_ptr<Forma::MappedState<Dot>>, parts> dots;
    std::shared_ptr<Forma::MappedState<float>> in_frame;
    std::shared_ptr<Forma::MappedState<float>> in_hand;
};

/**
 * @brief The film and its earlier moments as the layers join.frag reads.
 *
 * Each layer also carries one vec4 of the table, so every layer that has one is
 * given its first value here.
 */
Kriya::ChimeraBuilder film_layers(const std::shared_ptr<Core::Window>& window,
    const std::shared_ptr<Buffers::VideoContainerBuffer>& frames, const Table& table)
{
    auto past = std::make_shared<Kakshya::TextureCollection>(
        Kakshya::TextureCollectionSpec {
            .width = reel.width, .height = reel.height, .ring_layers = reel.kept });

    auto builder = create_chimera(
        { .width = reel.width, .height = reel.height, .ring_frames = reel.moments },
        { .target_window = window, .fragment_shader = "join.frag.spv" });
    builder.record(Kriya::BufferOperation::capture_to_collection(frames, past));

    const auto first = pack(table);
    for (size_t i = 0; i < reel.moments; ++i) {
        builder.layer().from(past).lag(reel.moment_gap * i);
        if (i < first.size()) {
            builder.params(first[i]);
        }
    }
    return builder;
}

/**
 * @brief Put the dots, the row and the two lines of words over the film.
 *
 * The dots and the row are on a surface seen in the shader's units. The words
 * are on a plain one, since a view that scales would stretch text.
 */
Views place_views(const std::shared_ptr<Core::Window>& window, const std::shared_ptr<Table>& table)
{
    Views views {
        .in_frame = std::make_shared<Forma::MappedState<float>>(),
        .in_hand = std::make_shared<Forma::MappedState<float>>(),
    };

    auto marks = Forma::create_surface({ .window = window, .name = "join" });
    marks.set_view(Kinesis::ortho(-board.half_window.x, board.half_window.x, -1.0F, 1.0F));
    views.row = Forma::create<std::vector<glm::vec2>>(marks, row_form(table), row_of(*table)).state;
    for (size_t i = 0; i < parts; ++i) {
        views.dots[i] = Forma::create<Dot>(marks, dot_form(table, i), dot_of(*table, i)).state;
    }

    auto captions = Forma::create_surface({ .window = window, .name = "join_captions" });
    Forma::readout(captions, captions.bottom_strip(0.12F, 0.01F), views.in_frame, [](float code) {
        if (code > 0.0F) {
            return "in the frame: the film, " + spoken(code);
        }
        return std::string("drop a part in the frame. drag the film to draw one, "
                           "space fills the window");
    });
    Forma::readout(captions, captions.top_strip(0.12F, 0.01F), views.in_hand,
        [](float code) { return code > 0.0F ? "this one: " + spoken(code) : std::string(" "); });

    return views;
}

/** @brief Write every view from the table as it now is. */
void show(const Views& views, const Table& table)
{
    views.row->write(row_of(table));
    for (size_t i = 0; i < parts; ++i) {
        views.dots[i]->write(dot_of(table, i));
    }

    float named = 0.0F;
    if (const auto one = marked(table); one && !table.whole) {
        named = coded(carried(table, *one));
    }
    hold_at(*views.in_frame, coded(chain_of(table)));
    hold_at(*views.in_hand, named);
}

}

/**
 * @brief Six parts, a film, and a frame in the middle of it.
 *
 * Drop a part in the frame and the frame shows what it does. Drop more and they
 * are done one after another, left to right along the row at the frame's foot.
 * Drag along the row to reorder, drag out of the frame to take one back. Parts
 * outside still join on touch and tear when pulled, and a joined body dropped in
 * arrives with its order. Drag on the film to draw another frame, Space shows it
 * on the whole window, R lays everything out again.
 */
void compose()
{
    auto window = create_window({ "Touch to join", 1920, 1080 });
    auto [film, sound] = choose_video({ .target_width = reel.width, .target_height = reel.height });
    if (!film) {
        return;
    }
    film->set_looping(true);

    auto table = std::make_shared<Table>();
    auto builder = film_layers(window, get_associated_buffer(film | Graphics), *table);
    const auto views = place_views(window, table);

    builder.every(1.0 / 60.0, [table, views](auto& set) {
        advance(*table);
        const auto shown = pack(*table);
        for (size_t i = 0; i < shown.size(); ++i) {
            set.params(i, shown[i]);
        }
        show(views, *table);
    });

    on_key_pressed(window, IO::Keys::R, [table] { *table = {}; });
    on_key_pressed(window, IO::Keys::Space, [table] { table->whole = !table->whole; });

    store(builder.start());
    window->show();
}
