#include "MayaFlux/Kinesis/Geometry2D.hpp"
#include "MayaFlux/Kinesis/PathShape.hpp"
#include "MayaFlux/MayaFlux.hpp"

void settings()
{
}

namespace {

namespace Forma = MayaFlux::Portal::Forma;

/** The two windows, which also name the two pasts a piece can read. */
enum Room : uint8_t {
    Film,
    Canvas
};

/** Both windows, and the image the canvas is also drawn into. */
constexpr struct {
    uint32_t width = 1280;
    uint32_t height = 720;
    float aspect = 16.0F / 9.0F;
} pane;

/** The pasts kept on the graphics card: eight seconds of the film and of the canvas. */
constexpr struct {
    uint32_t film_width = 1920;
    uint32_t film_height = 1080;
    uint32_t moments = 240; ///< cut.frag holds this too
    uint32_t every = 2; ///< Window frames from one kept moment to the next
    uint32_t margin = 4; ///< Oldest moments left alone, since they are overwritten next
} past;

/** The most moments back a piece shows. */
constexpr uint32_t furthest = past.moments - past.margin - 1;

/** What counts as a cut, and what hands do to one. */
constexpr struct {
    float step = 0.008F; ///< Pointer travel between two points of a drawn ring
    size_t points = 64;
    float least = 0.1F; ///< A ring narrower or flatter than this is ignored
    float home = 0.07F; ///< A film piece let go this near its hole goes back into it
    float reach = 2.0F; ///< Half window heights of travel to go fully back
    float grab = 0.035F; ///< This near its edge, a piece on the canvas turns and resizes
    float smallest = 0.2F;
    float largest = 5.0F;
    uint32_t replay = 30; ///< Moments behind that a cut of the canvas starts
    glm::vec2 lift { 0.02F, -0.035F }; ///< Where a new cut springs to
} cutting;

/** The strip along the foot of the canvas, where each piece's time is set. */
constexpr struct {
    float height = 0.24F;
    float thumb = 0.17F;
    float inset = 0.1F;
    float reach = 0.08F; ///< A mark this near the pointer is taken
} strip;

/** Colours are linear. Distances are in pixels. */
constexpr struct {
    glm::vec4 rim { 0.85F, 0.83F, 0.76F, 1.0F };
    glm::vec4 hole { 0.020F, 0.018F, 0.026F, 1.0F };
    glm::vec4 board { 0.045F, 0.042F, 0.052F, 1.0F };
    glm::vec4 rail { 0.008F, 0.008F, 0.011F, 0.9F };
    glm::vec4 shade { 0.0F, 0.0F, 0.0F, 0.45F };
    float rim_half = 1.5F;
    float hole_depth = 24.0F;
    float shadow = 22.0F;
    glm::vec2 fall { 9.0F, -13.0F };
} look;

/** A closed ring where it was cut, the triangles that fill it and its middle. */
struct Outline {
    std::vector<glm::vec2> ring;
    std::vector<std::array<uint32_t, 3>> triangles;
    glm::vec2 middle {};
};

/** One cut: what it reads, where it lies and how it has been handled. */
struct Piece {
    Outline cut;
    Room source {}; ///< Whose past it shows
    Room room {}; ///< The window it lies in
    glm::vec2 at {}; ///< Where its middle is now
    float turn {};
    float size { 1.0F };
    uint32_t lag {}; ///< Moments behind

    glm::vec2 grip {};
    glm::vec2 arm {}; ///< From the middle to the pointer when a turn began
    float turn_from {};
    float size_from {};
    bool turning {};

    uint32_t id {};
    std::shared_ptr<Forma::MappedState<float>> moment;
};

/** A ring of past frames on the graphics card. */
struct Reel {
    std::shared_ptr<Buffers::TextureArrayBuffer> layers;
    uint32_t head {};
    uint32_t kept {}; ///< Moments written so far, up to those that can be read
};

/** One window: its surface, what is drawn as picture and what is drawn over it. */
struct Sheet {
    std::shared_ptr<Core::Window> window;
    Forma::Surface surface;
    std::shared_ptr<Buffers::FormaBuffer> picture; ///< On the canvas, also fed back into its past
    std::shared_ptr<Buffers::FormaBuffer> marks;
    std::shared_ptr<Forma::MappedState<float>> ground;
    std::shared_ptr<Forma::MappedState<float>> lasso;
};

struct Table {
    std::array<Reel, 2> reels;
    std::vector<Sheet> sheets;
    std::vector<std::shared_ptr<Piece>> pieces;
    std::shared_ptr<Piece> held;
    std::shared_ptr<Piece> under;
    std::shared_ptr<Piece> loose; ///< Let go, and waiting for the window the pointer turns up in
    std::shared_ptr<Piece> sliding; ///< Held by its mark on the strip
    std::vector<glm::vec2> drawing;
    Room drawn_in {};
    glm::vec2 pixel {};
    uint32_t strip_id {};
    uint32_t frame {};
};

/** @brief The vertex weight that makes cut.frag read so many moments back in a past. */
float moment_of(const Table& table, Room source, uint32_t lag)
{
    const Reel& reel = table.reels[source];
    const uint32_t back = std::min(lag, std::max(reel.kept, 1U) - 1U);
    const uint32_t layer = (reel.head + past.moments - 1U - back) % past.moments;
    return -1.0F - (source * past.moments + layer);
}

/** @brief How many moments back a piece carried this far from home shows, on the film. */
uint32_t lag_of(const Piece& piece)
{
    const glm::vec2 carried = (piece.at - piece.cut.middle) * glm::vec2(pane.aspect, 1.0F);
    return std::min(glm::length(carried) / cutting.reach, 1.0F) * furthest;
}

/** @brief A ring with every point sent through @p fn. */
std::vector<glm::vec2> each_point(std::span<const glm::vec2> ring, auto fn)
{
    return ring | std::views::transform(fn) | std::ranges::to<std::vector>();
}

/** @brief A piece's ring as the piece now lies: sized, turned and moved. */
std::vector<glm::vec2> placed_ring(const Piece& piece)
{
    const glm::vec2 wide(pane.aspect, 1.0F);
    const float c = std::cos(piece.turn) * piece.size;
    const float n = std::sin(piece.turn) * piece.size;
    const glm::mat2 spin(c, n, -n, c);
    return each_point(piece.cut.ring, [&](glm::vec2 home) {
        return piece.at + spin * ((home - piece.cut.middle) * wide) / wide;
    });
}

/** @brief The ring with its first point again at the end, as a line needs it. */
std::vector<glm::vec2> closed(std::vector<glm::vec2> ring)
{
    ring.push_back(ring.front());
    return ring;
}

/** @brief A box as an outline: the windows' grounds and the strip. */
Outline box(Kinesis::AABB2D area)
{
    return { .ring = { area.min, { area.max.x, area.min.y }, area.max, { area.min.x, area.max.y } },
        .triangles = { { 0, 1, 2 }, { 0, 2, 3 } } };
}

/**
 * @brief Fill a cut wherever its ring now lies, still reading from where it was cut.
 * @param weight A moment from moment_of(), or zero for the plain colour.
 */
void fill(std::vector<Kakshya::Vertex>& out, const Outline& cut, std::span<const glm::vec2> at,
    glm::vec4 color, float weight)
{
    for (const auto& triangle : cut.triangles) {
        for (const uint32_t i : triangle) {
            const glm::vec2 home = cut.ring[i];
            out.push_back({ .position = glm::vec3(at[i], 0.0F),
                .color = color,
                .scalar = weight,
                .uv = { 0.5F + 0.5F * home.x, 0.5F - 0.5F * home.y } });
        }
    }
}

/** @brief A line of one colour along a ring. */
void rim(std::vector<Kakshya::Vertex>& out, std::span<const glm::vec2> ring, glm::vec2 pixel)
{
    Forma::Geometry::banded(-look.rim_half, look.rim_half,
        [](glm::vec2, float) { return look.rim; })(ring, pixel, out);
}

/** @brief The hole a film piece left: ink, darkest just inside its edge. */
void hollow(std::vector<Kakshya::Vertex>& out, const Outline& cut, glm::vec2 pixel)
{
    fill(out, cut, cut.ring, look.hole, 0.0F);
    Forma::Geometry::banded(-look.hole_depth, 0.0F, [](glm::vec2, float side) {
        return glm::vec4(0.0F, 0.0F, 0.0F, side);
    })(cut.ring, pixel, out);
    rim(out, cut.ring, pixel);
}

/** @brief The soft shadow a lifted piece casts. */
void shadow(std::vector<Kakshya::Vertex>& out, const Outline& cut, std::span<const glm::vec2> ring,
    glm::vec2 pixel)
{
    const glm::vec2 by = look.fall * pixel;
    const auto fallen = each_point(ring, [by](glm::vec2 point) { return point + by; });
    fill(out, cut, fallen, look.shade, 0.0F);
    Forma::Geometry::banded(0.0F, look.shadow, [](glm::vec2, float side) {
        return glm::vec4(glm::vec3(look.shade), look.shade.a * (1.0F - side));
    })(fallen, pixel, out);
}

/** @brief Give an element its vertices, with one unseen triangle when there are none. */
void hand_over(std::vector<uint8_t>& out, std::vector<Kakshya::Vertex>& verts)
{
    if (verts.empty()) {
        verts.assign(3, { .position = glm::vec3(-2.0F, -2.0F, 0.0F), .color = glm::vec4(0.0F) });
    }
    Forma::Geometry::write_verts(out, verts);
}

/** @brief Where a drawn line first closes on itself, or all of it when it never does. */
std::vector<glm::vec2> first_loop(std::span<const glm::vec2> path)
{
    for (size_t j = 2; j + 1 < path.size(); ++j) {
        const glm::vec2 along = path[j + 1] - path[j];
        for (size_t i = 0; i + 1 < j; ++i) {
            const glm::vec2 edge = path[i + 1] - path[i];
            const float turn = Kinesis::cross_2d(edge, along);
            if (turn == 0.0F) {
                continue;
            }
            const float on_edge = Kinesis::cross_2d(path[j] - path[i], along) / turn;
            const float on_along = Kinesis::cross_2d(path[j] - path[i], edge) / turn;
            if (on_edge >= 0.0F && on_edge <= 1.0F && on_along >= 0.0F && on_along <= 1.0F) {
                std::vector<glm::vec2> loop { path[i] + edge * on_edge };
                loop.insert(loop.end(), path.begin() + i + 1, path.begin() + j + 1);
                return loop;
            }
        }
    }
    return { path.begin(), path.end() };
}

/** @brief The outline a drawn line cuts, or nothing when it encloses too little. */
std::optional<Outline> outline_of(std::span<const glm::vec2> path)
{
    auto loop = first_loop(path);
    if (loop.size() < 3) {
        return std::nullopt;
    }

    glm::vec2 low = loop.front();
    glm::vec2 high = loop.front();
    for (const glm::vec2 point : loop) {
        low = glm::min(low, point);
        high = glm::max(high, point);
    }
    if (high.x - low.x < cutting.least || high.y - low.y < cutting.least) {
        return std::nullopt;
    }

    loop.push_back(loop.front());
    Outline cut { .ring = Kinesis::resample_uniform(loop, cutting.points + 1),
        .triangles = {},
        .middle = (low + high) * 0.5F };
    cut.ring.pop_back();
    cut.triangles = Kinesis::triangulate_polygon(cut.ring);
    if (cut.triangles.empty()) {
        return std::nullopt;
    }
    return cut;
}

/** @brief Draw a piece over the others of its window, under the strip. */
void raise(Table& table, const Piece& piece)
{
    Forma::Layer& layer = table.sheets[piece.room].surface.layer();
    layer.bring_to_front(piece.id);
    if (piece.room == Canvas) {
        layer.bring_to_front(table.strip_id);
    }
}

/** @brief Take a piece's element out of the window it is in. */
void hide(Table& table, const Piece& piece)
{
    Forma::destroy(table.sheets[piece.room].surface, piece.id);
}

/** @brief Take a piece away for good, and with it its hole. */
void discard(Table& table, std::shared_ptr<Piece> piece)
{
    hide(table, *piece);
    std::erase(table.pieces, piece);
    for (auto* holder : { &table.held, &table.under, &table.loose, &table.sliding }) {
        if (*holder == piece) {
            holder->reset();
        }
    }
}

void lift(const std::shared_ptr<Table>& table);

/** @brief Drawing a ring on this element with the right button cuts. */
void wire_lasso(Forma::Context& pointer, uint32_t id,
    const std::shared_ptr<Table>& table, Room room)
{
    pointer.subscribe_drag(id, IO::MouseButtons::Right,
        [table](uint32_t, glm::vec2 at) {
            if (!table->drawing.empty()
                && glm::distance(table->drawing.back(), at) >= cutting.step) {
                table->drawing.push_back(at);
            }
        },
        [table, room](uint32_t, glm::vec2 at) {
            table->drawing = { at };
            table->drawn_in = room;
        },
        [table](uint32_t, glm::vec2) { lift(table); });
}

/** @brief Take hold of a piece: by its edge on the canvas to turn and size it, else to move it. */
void take(Table& table, const std::shared_ptr<Piece>& piece, glm::vec2 at)
{
    piece->turning = piece->room == Canvas
        && Kinesis::stroke_bounds(closed(placed_ring(*piece)), cutting.grab)(at);
    piece->arm = (at - piece->at) * glm::vec2(pane.aspect, 1.0F);
    piece->turn_from = piece->turn;
    piece->size_from = piece->size;
    piece->grip = piece->at - at;

    table.held = piece;
    table.loose.reset();
    raise(table, *piece);
}

/** @brief Follow the pointer with whatever the hand has. */
void drag(Piece& piece, glm::vec2 at)
{
    if (!piece.turning) {
        piece.at = at + piece.grip;
        return;
    }
    const glm::vec2 arm = (at - piece.at) * glm::vec2(pane.aspect, 1.0F);
    const float grown = glm::length(arm) / std::max(glm::length(piece.arm), 0.001F);
    piece.size = glm::clamp(piece.size_from * grown, cutting.smallest, cutting.largest);
    piece.turn = piece.turn_from + std::atan2(arm.y, arm.x) - std::atan2(piece.arm.y, piece.arm.x);
}

/** @brief Let go. A film piece over its hole heals, any other moved one waits for the pointer. */
void let_go(Table& table, const std::shared_ptr<Piece>& piece)
{
    table.held.reset();
    if (piece->turning) {
        return;
    }
    const bool home = piece->room == Film && piece->source == Film
        && glm::distance(piece->at, piece->cut.middle) < cutting.home;
    if (home) {
        discard(table, piece);
        return;
    }
    table.loose = piece;
}

/** @brief A piece, drawn, moved, turned and cut across as one element. */
Forma::Geometry::Form<float> piece_form(const std::shared_ptr<Table>& table,
    const std::shared_ptr<Piece>& piece)
{
    const auto draw = [table, piece](
                          float weight, std::vector<uint8_t>& out, Forma::Element& element) {
        const auto ring = placed_ring(*piece);
        std::vector<Kakshya::Vertex> verts;
        shadow(verts, piece->cut, ring, table->pixel);
        fill(verts, piece->cut, ring, glm::vec4(1.0F), weight);
        rim(verts, ring, table->pixel);
        hand_over(out, verts);

        element.contains = Kinesis::union_bounds(
            Kinesis::polygon_bounds(ring), Kinesis::stroke_bounds(closed(ring), cutting.grab));
    };

    const auto wire = [table, piece](Forma::Context& pointer, uint32_t id, const auto&) {
        pointer.subscribe_drag(id, IO::MouseButtons::Left,
            [piece](uint32_t, glm::vec2 at) { drag(*piece, at); },
            [table, piece](uint32_t, glm::vec2 at) { take(*table, piece, at); },
            [table, piece](uint32_t, glm::vec2) { let_go(*table, piece); });
        pointer.on_enter(id, [table, piece](uint32_t) { table->under = piece; });
        pointer.on_leave(id, [table](uint32_t) { table->under.reset(); });
        wire_lasso(pointer, id, table, piece->room);
    };

    return { draw, Portal::Graphics::PrimitiveTopology::TRIANGLE_LIST, 0, wire };
}

/** @brief Give a piece an element in the window it lies in. */
void show(const std::shared_ptr<Table>& table, const std::shared_ptr<Piece>& piece)
{
    Sheet& sheet = table->sheets[piece->room];
    const auto made = Forma::create<float>(sheet.surface, sheet.picture,
        piece_form(table, piece), moment_of(*table, piece->source, piece->lag));
    piece->id = made.element.id;
    piece->moment = made.state;
    raise(*table, *piece);
}

/** @brief Turn what was drawn into a piece of the window it was drawn in. */
void lift(const std::shared_ptr<Table>& table)
{
    auto cut = outline_of(table->drawing);
    table->drawing.clear();
    if (!cut) {
        return;
    }

    auto piece = std::make_shared<Piece>();
    piece->cut = std::move(*cut);
    piece->source = table->drawn_in;
    piece->room = table->drawn_in;
    piece->at = piece->cut.middle + cutting.lift;
    piece->lag = piece->room == Film ? lag_of(*piece) : cutting.replay;
    table->pieces.push_back(piece);
    show(table, piece);
}

/** @brief The pointer has turned up in a window: a piece that was let go belongs there now. */
void arrive(const std::shared_ptr<Table>& table, Room room, glm::vec2 at)
{
    const auto piece = std::exchange(table->loose, nullptr);
    if (!piece) {
        return;
    }
    if (piece->room == room) {
        piece->at = glm::clamp(piece->at, glm::vec2(-1.0F), glm::vec2(1.0F));
        return;
    }
    hide(*table, *piece);
    piece->room = room;
    piece->at = at;
    show(table, piece);
}

/** @brief What lies under everything: the film and its holes, or the bare board. */
Forma::Geometry::Form<float> ground_form(const std::shared_ptr<Table>& table, Room room)
{
    const Outline window = box({ .min = glm::vec2(-1.0F), .max = glm::vec2(1.0F) });

    const auto draw = [table, room, window](
                          float weight, std::vector<uint8_t>& out, Forma::Element& element) {
        std::vector<Kakshya::Vertex> verts;
        if (room == Film) {
            fill(verts, window, window.ring, glm::vec4(1.0F), weight);
            for (const auto& piece : table->pieces) {
                if (piece->source == Film) {
                    hollow(verts, piece->cut, table->pixel);
                }
            }
        } else {
            fill(verts, window, window.ring, look.board, 0.0F);
        }
        hand_over(out, verts);
        element.contains = [](glm::vec2) { return true; };
    };

    const auto wire = [table, room](Forma::Context& pointer, uint32_t id, const auto&) {
        wire_lasso(pointer, id, table, room);
    };

    return { draw, Portal::Graphics::PrimitiveTopology::TRIANGLE_LIST, 0, wire };
}

/** @brief The ring being drawn, kept out of the canvas's past. Takes no pointer. */
Forma::Geometry::Form<float> lasso_form(const std::shared_ptr<Table>& table, Room room)
{
    const auto draw = [table, room](float, std::vector<uint8_t>& out, Forma::Element& element) {
        std::vector<Kakshya::Vertex> verts;
        if (table->drawn_in == room && table->drawing.size() > 2) {
            rim(verts, table->drawing, table->pixel);
        }
        hand_over(out, verts);
        element.contains = [](glm::vec2) { return false; };
    };
    return { draw, Portal::Graphics::PrimitiveTopology::TRIANGLE_LIST, 0, {} };
}

/** @brief Where a piece so many moments back has its mark: now at the right, the oldest left. */
float mark_x(uint32_t lag)
{
    const float back = lag;
    return glm::mix(1.0F - strip.inset, -1.0F + strip.inset, back / furthest);
}

/** @brief The moments back that a mark dragged to here stands for. */
uint32_t lag_at(float x)
{
    const float share = (1.0F - strip.inset - x) / (2.0F - 2.0F * strip.inset);
    return glm::clamp(share, 0.0F, 1.0F) * furthest;
}

/** @brief The piece as its mark on the strip: its own shape, small, showing what it shows. */
void thumbnail(std::vector<Kakshya::Vertex>& out, const Table& table, const Piece& piece)
{
    glm::vec2 reach(0.001F);
    for (const glm::vec2 home : piece.cut.ring) {
        reach = glm::max(reach, glm::abs(home - piece.cut.middle));
    }
    const float scale = strip.thumb * 0.5F / std::max(reach.x * pane.aspect, reach.y);
    const glm::vec2 centre(mark_x(piece.lag), -1.0F + strip.height * 0.5F);

    const auto ring = each_point(piece.cut.ring,
        [&](glm::vec2 home) { return centre + (home - piece.cut.middle) * scale; });
    fill(out, piece.cut, ring, glm::vec4(1.0F), moment_of(table, piece.source, piece.lag));
    rim(out, ring, table.pixel);
}

/** @brief The strip and its marks. Slide a mark and its piece goes back in time. */
Forma::Geometry::Form<float> strip_form(const std::shared_ptr<Table>& table)
{
    const Outline rail = box({ .min = glm::vec2(-1.0F), .max = { 1.0F, -1.0F + strip.height } });

    const auto draw = [table, rail](float, std::vector<uint8_t>& out, Forma::Element& element) {
        std::vector<Kakshya::Vertex> verts;
        fill(verts, rail, rail.ring, look.rail, 0.0F);
        for (const auto& piece : table->pieces) {
            if (piece->room == Canvas) {
                thumbnail(verts, *table, *piece);
            }
        }
        hand_over(out, verts);
        element.contains = [](glm::vec2 point) { return point.y < -1.0F + strip.height; };
    };

    const auto wire = [table](Forma::Context& pointer, uint32_t id, const auto&) {
        pointer.subscribe_drag(id, IO::MouseButtons::Left,
            [table](uint32_t, glm::vec2 at) {
                if (table->sliding) {
                    table->sliding->lag = lag_at(at.x);
                }
            },
            [table](uint32_t, glm::vec2 at) {
                const auto marked = table->pieces
                    | std::views::filter([](const auto& piece) { return piece->room == Canvas; })
                    | std::ranges::to<std::vector>();
                const auto marks = marked
                    | std::views::transform(
                        [](const auto& piece) { return glm::vec2(mark_x(piece->lag), 0.0F); })
                    | std::ranges::to<std::vector>();
                if (const auto near = Kinesis::nearest_point(marks, { at.x, 0.0F }, strip.reach)) {
                    table->sliding = marked[*near];
                }
            },
            [table](uint32_t, glm::vec2) { table->sliding.reset(); });
    };

    return { draw, Portal::Graphics::PrimitiveTopology::TRIANGLE_LIST, 0, wire };
}

/** @brief Open a window with a surface and the two buffers that can read both pasts. */
Sheet open_sheet(
    const std::string& title, const std::string& name, const std::array<Reel, 2>& reels)
{
    auto window = create_window({ title, pane.width, pane.height });
    auto surface = Forma::create_surface({ .window = window, .name = name });

    auto config = surface.render_config({
        .fragment_shader = "cut.frag.spv",
        .additional_textures = {
            { .name = "film", .image = reels[Film].layers->get_texture() },
            { .name = "canvas", .image = reels[Canvas].layers->get_texture() },
        },
    });
    auto picture = Forma::create_buffer(config);
    config.draw_priority = 1;
    auto marks = Forma::create_buffer(config);

    return { .window = window, .surface = surface, .picture = picture, .marks = marks };
}

/** @brief Make a ring of past frames of one size. */
std::shared_ptr<Buffers::TextureArrayBuffer> make_reel(uint32_t width, uint32_t height,
    Portal::Graphics::ImageFormat format)
{
    return vega.TextureArrayBuffer(Kakshya::VideoStreamSpec {
               .width = width, .height = height, .format = format, .ring_frames = past.moments })
        | Graphics;
}

/** @brief Give each window its ground and the element that shows the ring being drawn. */
void furnish(const std::shared_ptr<Table>& table)
{
    for (const Room room : { Film, Canvas }) {
        Sheet& sheet = table->sheets[room];
        sheet.ground = Forma::create<float>(sheet.surface, sheet.picture,
            ground_form(table, room), moment_of(*table, Film, 0))
                           .state;
        sheet.lasso = Forma::create<float>(sheet.surface, sheet.marks,
            lasso_form(table, room), 0.0F)
                          .state;
    }
}

/** @brief Count the moments a reel has gained. */
void count(Reel& reel)
{
    if (const uint32_t head = reel.layers->get_write_head(); head != reel.head) {
        reel.head = head;
        reel.kept = std::min(reel.kept + 1U, past.moments - past.margin);
    }
}

/** @brief Each frame: keep the canvas, then draw everything from where it now is. */
void tick(Table& table, const std::shared_ptr<Portal::Graphics::ImageTarget>& drawn)
{
    if (++table.frame % past.every == 0) {
        table.reels[Canvas].layers->push_layer_async(drawn->image());
    }
    for (Reel& reel : table.reels) {
        count(reel);
    }

    for (const auto& piece : table.pieces) {
        if (piece->room == Film) {
            piece->lag = lag_of(*piece);
        }
        piece->moment->write(moment_of(table, piece->source, piece->lag));
    }
    for (const Sheet& sheet : table.sheets) {
        sheet.ground->write(moment_of(table, Film, 0));
        sheet.lasso->write(0.0F);
    }
}

/** @brief Write a readout's state only when it differs, so its text is drawn only then. */
void hold_at(Forma::MappedState<float>& state, float value)
{
    if (state.value != value) {
        state.write(value);
    }
}

}

/**
 * @brief A film to cut pieces from, and a canvas to compose them on.
 *
 * In the film window right drag round anything and it lifts off, leaving a hole.
 * Carry it away from the hole and it shows that place further back in time.
 * Let it go outside the window and move to the canvas: it is there. On the
 * canvas, drag inside a piece to move it and drag its edge to turn and resize
 * it. Each has a mark on the strip at the foot; slide the mark left to send
 * the piece back in time. The canvas keeps its own past, so right drag on it
 * too, and what you made is a piece again. Delete removes the piece under the
 * pointer, R clears all.
 */
void compose()
{
    auto [film, sound] = choose_video(
        { .target_width = past.film_width, .target_height = past.film_height });
    if (!film) {
        return;
    }
    film->set_looping(true);

    auto table = std::make_shared<Table>();
    using Portal::Graphics::ImageFormat;
    table->reels[Film].layers = make_reel(past.film_width, past.film_height, ImageFormat::RGBA8);
    table->reels[Canvas].layers = make_reel(pane.width, pane.height, ImageFormat::RGBA8_SRGB);

    auto write = Kriya::BufferOperation::capture_to_ring(
        get_associated_buffer(film | Graphics), table->reels[Film].layers);
    write.every_n_cycles(past.every);
    auto pipeline = create_buffer_pipeline();
    *pipeline >> std::move(write);
    pipeline->execute_frame_rate();

    table->sheets.push_back(open_sheet("Cut a part out", "film", table->reels));
    table->sheets.push_back(open_sheet("Canvas", "canvas", table->reels));
    table->pixel = 2.0F / glm::vec2(pane.width, pane.height);

    auto drawn = Portal::Graphics::get_texture_manager().create_image_target({
        .width = pane.width,
        .height = pane.height,
        .format = Portal::Graphics::ImageFormat::RGBA8_SRGB,
        .continuous = true,
    });
    const auto& composed = table->sheets[Canvas].picture;
    composed->get_render_processor()->add_target_image(drawn, composed);

    furnish(table);

    Sheet& canvas = table->sheets[Canvas];
    const auto marks = Forma::create<float>(canvas.surface, canvas.marks, strip_form(table), 0.0F);
    table->strip_id = marks.element.id;

    Sheet& front = table->sheets[Film];
    auto seconds = std::make_shared<Forma::MappedState<float>>();
    seconds->write(-1.0F);
    const auto foot = front.surface.bottom_strip(0.12F, 0.01F);
    Forma::readout(front.surface, foot, seconds, [](float value) {
        if (value < 0.0F) {
            return std::string("right drag round anything to cut it out. "
                               "drag it outside to take it to the canvas");
        }
        return std::format("{:.1f} seconds ago", value);
    });

    auto hint = std::make_shared<Forma::MappedState<float>>();
    hint->write(0.0F);
    Forma::readout(canvas.surface, canvas.surface.top_strip(0.12F, 0.01F), hint, [](float) {
        return std::string("drag to move, edge to turn, right drag to cut from what you made");
    });

    front.surface.each_frame("cut", [table, drawn, seconds, strip_state = marks.state] {
        tick(*table, drawn);
        strip_state->write(0.0F);

        const auto& marked = table->held ? table->held : table->under;
        float ago = -1.0F;
        if (marked && marked->room == Film) {
            ago = std::round(marked->lag * past.every / 6.0F) / 10.0F;
        }
        hold_at(*seconds, ago);
    });

    for (const Room room : { Film, Canvas }) {
        const auto& window = table->sheets[room].window;
        on_mouse_move(window, [table, room](double x, double y) {
            const glm::vec2 size(table->sheets[room].surface.extent());
            const glm::vec2 pointer(x, y);
            arrive(table, room, pointer / size * glm::vec2(2.0F, -2.0F) + glm::vec2(-1.0F, 1.0F));
        });
        on_key_pressed(window, IO::Keys::R, [table] {
            while (!table->pieces.empty()) {
                discard(*table, table->pieces.back());
            }
        });
        on_key_pressed(window, IO::Keys::Delete, [table] {
            if (table->under) {
                discard(*table, table->under);
            }
        });
        window->show();
    }
}
