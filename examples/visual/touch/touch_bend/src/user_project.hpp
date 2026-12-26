#include "MayaFlux/Kakshya/NDData/MeshInsertion.hpp"
#include "MayaFlux/Kinesis/Geometry2D.hpp"
#include "MayaFlux/MayaFlux.hpp"

void settings()
{
}

namespace {

namespace Forma = MayaFlux::Portal::Forma;
using Value = std::shared_ptr<Forma::MappedState<float>>;
using Button = std::shared_ptr<Forma::MappedState<bool>>;
using Filter = std::shared_ptr<Nodes::Filters::IIR>;

/** The sheet, the panel images it wears and how it follows its controls. */
constexpr struct {
    uint32_t width = 1024; ///< Pixels of each panel image
    uint32_t height = 768;
    float half_wide = 1.33F; ///< The sheet, shaped as the panels are
    float half_high = 1.0F;
    uint32_t tiles_across = 24; ///< Pieces the sheet flies apart into
    uint32_t tiles_down = 18;
    uint32_t cells = 5; ///< Cells along each side of a piece, so it bends smoothly
    float follow = 0.09F; ///< Share of the way the sheet goes each frame
} sheet;

/** How the sheet bends; sheet.vert holds the same numbers. */
constexpr struct {
    float crease_x = 0.3F; ///< Where the fold runs down the sheet
    float crease_y = 0.38F; ///< Where the fold over runs across it
    float round = 0.22F; ///< Length of sheet a crease curves through
    float most = 2.7F; ///< Radians a flap turns at full
    float floor = -1.25F; ///< Height the melting sheet pools at
} bend;

/** The filters' lengths, and the most paint a face keeps. */
constexpr struct {
    size_t forward = 32; ///< Feedforward numbers read from the orange paint
    size_t back = 16; ///< Feedback numbers read from the green paint
    size_t most_points = 2500; ///< Painted points a face keeps
} limits;

/** Where a face is painted, in panel units. */
constexpr Kinesis::AABB2D canvas { .min = { -0.64F, -0.54F }, .max = { 0.64F, 0.54F } };

/** The inks, and what each one's paint is. */
constexpr std::array<glm::vec3, 5> inks {
    glm::vec3(0.95F, 0.32F, 0.12F), ///< Orange, the filter's feedforward curve
    glm::vec3(0.98F, 0.75F, 0.15F), ///< Yellow, the first grain's pitch
    glm::vec3(0.15F, 0.75F, 0.62F), ///< Green, the filter's feedback curve
    glm::vec3(0.30F, 0.40F, 0.95F), ///< Blue, the second grain's pitch
    glm::vec3(0.92F, 0.90F, 0.84F), ///< White, how often the grains gather
};

/** Places in inks. */
constexpr struct {
    size_t orange = 0;
    size_t yellow = 1;
    size_t green = 2;
    size_t blue = 3;
    size_t white = 4;
} ink;

/** As sheet.vert reads it. */
struct Shape {
    float fold {};
    float across {};
    float crumple {};
    float melt {};
    float scatter {};
    float wind_x {};
    float wind_y {};
    float time {};
    float side { 1.0F };
    float head { -0.8F }; ///< Where across the world the paint is being read
};

/** The readers of the past: one steady, one the folds bring in, and a cloud. */
constexpr size_t readers = 18;

/** What the readers take from the sheet, and where each is in its stretch. */
struct Memory {
    std::atomic<float> fold {}, across {}, melt {}, crumple {}, scatter {}, wind {}, loud { 0.6F };
    std::array<std::atomic<float>, readers> place {};
    std::array<double, readers> ratio {}; ///< How fast each reads, 1 standing still behind
};

struct Stroke {
    size_t ink {};
    std::vector<glm::vec2> points;
};

struct Face {
    std::vector<Stroke> strokes;
    Value painted; ///< Written to draw the strokes again
    std::shared_ptr<Buffers::MeshBuffer> mesh;
    Button wipe;
    std::array<Button, inks.size()> inks_held;
};

struct Piece {
    std::array<Face, 2> faces;
    Memory memory;
    std::array<Filter, 2> filters; ///< Each takes its numbers from one face's paint
    Shape shape;

    Value fold, across, melt, crumple, loud;
    std::shared_ptr<Forma::MappedState<glm::vec2>> wind;
    Button scatter;
    Value sweep, range;
    size_t ink {};
    /** Cycles a grain holds, taken up when its clock next starts again. */
    std::array<std::atomic<double>, 4> pitch { 8.0, 13.0, 19.0, 31.0 };
    std::array<std::atomic<uint32_t>, 2> rhythm { 48017, 40009 }; ///< Samples between gates
    glm::vec2 painted { -0.9F, 0.9F }; ///< How far across the paint reaches now

    float turn { -0.2F }; ///< The eye's way round the sheet, turned by scrolling
    float burst {}; ///< How scattered the sheet is asked to be, dying away by itself
    bool scattering {};
};

/** @brief The eye on the sheet, as far round as it has been turned. */
Kinesis::ViewTransform view(const Piece& piece)
{
    const glm::vec3 from(3.6F * std::sin(piece.turn), 0.3F, 3.6F * std::cos(piece.turn));
    return Kinesis::look_at_perspective(from, glm::vec3(0.0F, -0.1F, 0.0F),
        glm::radians(42.0F), 16.0F / 9.0F, 0.05F, 40.0F);
}

/** @brief Text on a panel, written once. */
void label(Forma::Surface& panel, Kinesis::AABB2D bounds, std::string text)
{
    auto once = std::make_shared<Forma::MappedState<float>>();
    Forma::readout(panel, bounds, once, [text = std::move(text)](float) { return text; });
    once->write(0.0F);
}

/** @brief A control's name and how far it stands, redrawn as it moves. */
void gauge(Forma::Surface& panel, Kinesis::AABB2D bounds, const Value& value, std::string name)
{
    Forma::readout(panel, bounds, value,
        [name = std::move(name)](float v) { return std::format("{} {:.0f}", name, v * 100.0F); });
    value->write(value->value);
}

/** @brief A rectangle of one colour that is true while held. */
Button button(Forma::Surface& panel, Kinesis::AABB2D region, glm::vec3 colour)
{
    const glm::vec3 lit = glm::mix(colour, glm::vec3(1.0F), 0.5F);
    return Forma::create<bool>(panel, Forma::Geometry::momentary(region, colour, lit), false).state;
}

/** @brief Start, carry on and end a stroke of paint. */
auto painting(const std::shared_ptr<Piece>& piece, size_t side)
{
    return [piece, side](Forma::Context& pointer, uint32_t id, const auto&) {
        const auto add = [piece, side](glm::vec2 at) {
            Face& face = piece->faces[side];
            auto& points = face.strokes.back().points;
            const glm::vec2 held = glm::clamp(at, canvas.min, canvas.max);
            if (!points.empty() && glm::distance(points.back(), held) < 0.012F) {
                return;
            }
            points.push_back(held);
            size_t total = 0;
            for (const Stroke& stroke : face.strokes) {
                total += stroke.points.size();
            }
            if (total > limits.most_points && face.strokes.size() > 1) {
                face.strokes.erase(face.strokes.begin());
            }
            face.painted->write(face.painted->value + 1.0F);
        };

        pointer.subscribe_drag(id, IO::MouseButtons::Left,
            [add](uint32_t, glm::vec2 at) { add(at); },
            [piece, side, add](uint32_t, glm::vec2 at) {
                piece->faces[side].strokes.push_back({ .ink = piece->ink, .points = {} });
                add(at);
            },
            [](uint32_t, glm::vec2) { });
    };
}

/** @brief The paint of a face, drawn thick, on the element that takes it. */
Forma::Geometry::Form<float> paint_form(const std::shared_ptr<Piece>& piece, size_t side)
{
    const auto draw = [piece, side](float, std::vector<uint8_t>& out, Forma::Element& element) {
        std::vector<Kakshya::LineVertex> verts;
        for (const Stroke& stroke : piece->faces[side].strokes) {
            const glm::vec4 colour(inks[stroke.ink], 1.0F);
            const auto line = Kinesis::polyline(stroke.points, colour, 11.0F);
            verts.insert(verts.end(), line.begin(), line.end());
        }
        if (verts.empty()) {
            const std::array unseen { glm::vec2(-3.0F), glm::vec2(-3.0F) };
            verts = Kinesis::polyline(unseen, glm::vec4(0.0F), 1.0F);
        }
        Forma::Geometry::write_verts(out, verts);
        element.contains = [](glm::vec2 at) { return canvas.contains(at); };
    };
    return { draw, Portal::Graphics::PrimitiveTopology::LINE_LIST, 0, painting(piece, side) };
}

/** @brief The inks, the wipe and the canvas, which both faces have. */
void furnish(const std::shared_ptr<Piece>& piece, size_t side, Forma::Surface& panel)
{
    Face& face = piece->faces[side];
    face.painted = Forma::create<float>(panel, paint_form(piece, side), 0.0F).state;
    for (size_t i = 0; i < inks.size(); ++i) {
        const float left = -0.42F + 0.18F * i;
        const Kinesis::AABB2D pot { .min = { left, 0.66F }, .max = { left + 0.12F, 0.82F } };
        face.inks_held[i] = button(panel, pot, inks[i]);
    }
    const Kinesis::AABB2D corner { .min = { -0.93F, -0.9F }, .max = { -0.75F, -0.7F } };
    face.wipe = button(panel, corner, glm::vec3(0.12F));
    label(panel, { .min = { -0.96F, -0.99F }, .max = { -0.66F, -0.91F } }, "wipe");
}

/** @brief A fader that lies across a face. */
Value across_fader(Forma::Surface& panel, Kinesis::AABB2D bounds, glm::vec3 track, glm::vec3 handle,
    float at)
{
    const auto form = Forma::Geometry::horizontal_fader(bounds, 0.07F, track, handle);
    return Forma::create<float>(panel, form, at).state;
}

/** @brief A fader that stands up a face. */
Value up_fader(Forma::Surface& panel, Kinesis::AABB2D bounds, glm::vec3 track, glm::vec3 handle,
    float at)
{
    const auto form = Forma::Geometry::vertical_fader(bounds, 0.09F, track, handle);
    return Forma::create<float>(panel, form, at).state;
}

/** Where the controls lie, the same on both faces. */
constexpr struct {
    Kinesis::AABB2D foot { .min = { -0.64F, -0.84F }, .max = { 0.64F, -0.66F } };
    Kinesis::AABB2D left { .min = { -0.93F, -0.52F }, .max = { -0.76F, 0.52F } };
    Kinesis::AABB2D right { .min = { 0.76F, -0.52F }, .max = { 0.93F, 0.52F } };
    Kinesis::AABB2D foot_name { .min = { -0.2F, -0.99F }, .max = { 0.3F, -0.86F } };
    Kinesis::AABB2D left_name { .min = { -0.97F, -0.65F }, .max = { -0.67F, -0.55F } };
    Kinesis::AABB2D right_name { .min = { 0.7F, -0.65F }, .max = { 0.99F, -0.55F } };
} places;

/** @brief The front: what bends the sheet. */
void front(Piece& piece, Forma::Surface& panel)
{
    const glm::vec3 track(0.05F);
    const glm::vec3 handle(0.9F, 0.85F, 0.75F);

    piece.fold = across_fader(panel, places.foot, track, handle, 0.12F);
    piece.across = up_fader(panel, places.left, track, handle, 0.0F);
    piece.melt = up_fader(panel, places.right, track, handle, 0.0F);
    const auto dial = Forma::Geometry::radial({ .min = { 0.66F, 0.6F }, .max = { 0.93F, 0.95F } },
        glm::radians(225.0F), glm::radians(-45.0F), handle, {}, 8.0F);
    piece.crumple = Forma::create<float>(panel, dial, 0.0F).state;
    const auto pad = Forma::Geometry::position_picker(
        { .min = { -0.93F, 0.6F }, .max = { -0.64F, 0.95F } }, handle, 18.0F);
    piece.wind = Forma::create<glm::vec2>(panel, pad, glm::vec2(0.5F)).state;
    piece.scatter = button(panel,
        { .min = { 0.75F, -0.9F }, .max = { 0.93F, -0.7F } }, glm::vec3(0.6F, 0.08F, 0.05F));

    gauge(panel, places.foot_name, piece.fold, "fold");
    gauge(panel, places.left_name, piece.across, "over");
    gauge(panel, places.right_name, piece.melt, "melt");
    gauge(panel, { .min = { 0.62F, 0.5F }, .max = { 0.99F, 0.6F } }, piece.crumple, "crush");
    label(panel, { .min = { -0.93F, 0.5F }, .max = { -0.6F, 0.6F } }, "wind");
    label(panel, { .min = { 0.64F, -0.99F }, .max = { 0.99F, -0.91F } }, "scatter");
}

/** @brief The back: how the sheet is read. */
void back(Piece& piece, Forma::Surface& panel)
{
    const glm::vec3 track(0.02F);
    const glm::vec3 handle(0.55F, 0.8F, 0.9F);

    piece.sweep = across_fader(panel, places.foot, track, handle, 0.68F);
    piece.range = up_fader(panel, places.left, track, handle, 0.4F);
    piece.loud = up_fader(panel, places.right, track, handle, 0.5F);

    gauge(panel, places.foot_name, piece.sweep, "read");
    gauge(panel, places.left_name, piece.range, "range");
    gauge(panel, places.right_name, piece.loud, "loud");
}

/** @brief Lines already on a face, so it has something to say before a hand arrives. */
void compose_paint(Face& face, size_t side)
{
    for (size_t i = 0; i < inks.size(); ++i) {
        const float phase = 1.7F * i + 2.3F * side;
        const float height = 0.36F - 0.19F * i;
        Stroke stroke { .ink = i, .points = {} };
        const float from = -0.6F + 0.11F * ((i * 3 + side) % 5);
        const float to = 0.6F - 0.09F * ((i * 2 + side) % 4);
        for (float x = from; x < to; x += 0.014F) {
            const float wave = std::sin(x * (3.0F + i * 1.3F) + phase);
            const float quiver = std::sin(x * (17.0F + i * 5.0F) + phase * 2.0F);
            stroke.points.emplace_back(x, height + 0.13F * wave + 0.025F * quiver * wave);
        }
        face.strokes.push_back(std::move(stroke));
    }
}

/**
 * @brief The sheet's grid, cut into pieces that share no point.
 *
 * Every point carries the middle of its piece as its colour, so sheet.vert can
 * send each piece off whole.
 */
Kakshya::MeshData pieces()
{
    std::vector<Kakshya::MeshVertex> verts;
    std::vector<uint32_t> indices;
    const glm::vec2 half(sheet.half_wide, sheet.half_high);
    const glm::vec2 tiles(sheet.tiles_across, sheet.tiles_down);
    const uint32_t stride = sheet.cells + 1;

    for (uint32_t row = 0; row < sheet.tiles_down; ++row) {
        for (uint32_t col = 0; col < sheet.tiles_across; ++col) {
            const uint32_t first = verts.size();
            const glm::vec2 corner(col, row);
            const glm::vec2 middle = ((corner + 0.5F) / tiles * 2.0F - 1.0F) * half;

            for (uint32_t j = 0; j < stride; ++j) {
                for (uint32_t i = 0; i < stride; ++i) {
                    const glm::vec2 within = glm::vec2(i, j) / glm::vec2(sheet.cells);
                    const glm::vec2 uv = (corner + within) / tiles;
                    verts.push_back({ .position = glm::vec3((uv * 2.0F - 1.0F) * half, 0.0F),
                        .color = glm::vec4(middle, 0.0F, 1.0F),
                        .uv = { uv.x, 1.0F - uv.y },
                        .normal = { 0.0F, 0.0F, 1.0F } });
                }
            }
            for (uint32_t j = 0; j < sheet.cells; ++j) {
                for (uint32_t i = 0; i < sheet.cells; ++i) {
                    const uint32_t a = first + j * stride + i;
                    const uint32_t c = a + stride;
                    indices.insert(indices.end(), { a, a + 1, c, a + 1, c + 1, c });
                }
            }
        }
    }

    auto data = Kakshya::MeshData::empty();
    Kakshya::MeshInsertion insert(data.vertex_variant, data.index_variant);
    const std::span bytes(reinterpret_cast<const uint8_t*>(verts.data()),
        verts.size() * sizeof(Kakshya::MeshVertex));
    const auto layout = Kakshya::VertexLayout::for_meshes(sizeof(Kakshya::MeshVertex));
    insert.insert_flat(bytes, indices, layout);
    data.layout = layout;
    data.layout.vertex_count = verts.size();
    return data;
}

/** @brief One face of the sheet in the window, printed with its panel. */
std::shared_ptr<Buffers::MeshBuffer> make_face(const std::shared_ptr<Piece>& piece,
    const std::shared_ptr<Core::Window>& window,
    const std::shared_ptr<Portal::Graphics::ImageTarget>& paper)
{
    auto mesh = vega.MeshBuffer(pieces()) | Graphics;
    mesh->setup_rendering({
        .target_window = window,
        .vertex_shader = "sheet.vert.spv",
        .fragment_shader = "sheet.frag.spv",
        .additional_textures = { { .name = "paper", .image = paper->image() } },
    });

    const auto render = mesh->get_render_processor();
    render->set_push_constant_size<Shape>();
    render->set_view_transform_source(
        [piece] { return view(*piece); }, true, Portal::Graphics::CullMode::NONE);
    return mesh;
}

/** @brief sheet.vert's crease(): turn what lies past it toward the eye. Keep the two alike. */
void crease(float& along, float& out, float at, float angle)
{
    const float past = along - at;
    if (past <= 0.0F || angle < 0.001F) {
        return;
    }
    const float radius = bend.round / angle;
    const float turned = std::min(past / radius, angle);
    const float beyond = std::max(past - bend.round, 0.0F);
    const float lift = out;
    const float sine = std::sin(turned);
    const float cosine = std::cos(turned);
    along = at + radius * sine + (beyond * cosine) - (lift * sine);
    out = radius * (1.0F - cosine) + (beyond * sine) + (lift * cosine);
}

float ridge(glm::vec2 p)
{
    return std::abs(std::sin(p.x * 2.1F + std::sin(p.y * 1.7F)))
        + std::abs(std::sin(p.y * 2.9F - p.x * 1.3F)) - 1.2F;
}

/** @brief sheet.vert's bent(): where a point of the flat sheet is now. Keep the two alike. */
glm::vec3 bent(const Shape& shape, glm::vec2 p)
{
    glm::vec3 q(p, 0.0F);
    const float c = shape.crumple;
    const glm::vec2 turned(p.y, p.x);
    q.z += c * 0.3F * ridge(p * 2.3F) + c * 0.1F * ridge(turned * 6.1F + 2.0F);
    q.x += c * 0.14F * ridge(turned * 2.7F + 3.1F);
    q.y += c * 0.14F * ridge(p * 3.1F + 7.7F);
    q.x *= 1.0F - 0.35F * c;
    q.y *= 1.0F - 0.35F * c;

    crease(q.y, q.z, bend.crease_y, shape.across * bend.most);
    crease(q.x, q.z, bend.crease_x, shape.fold * bend.most);

    const float low = std::clamp((1.0F - p.y) * 0.5F, 0.0F, 1.0F);
    const float drip = 0.5F + 0.5F * std::sin(p.x * 7.0F) * std::sin(p.x * 3.1F + 1.3F);
    q.y -= shape.melt * low * low * (0.7F + 1.3F * drip);
    if (const float under = bend.floor - q.y; under > 0.0F) {
        q.z += under * 0.8F;
        q.x *= 1.0F + under * 0.25F;
        q.y = bend.floor - under * 0.06F;
    }

    const glm::vec2 wind(shape.wind_x, shape.wind_y);
    if (const float blow = glm::length(wind); blow > 0.001F) {
        const float wave = std::sin(glm::dot(p, wind / blow) * 4.5F - shape.time * 6.0F);
        q.z += blow * 0.2F * wave * (0.35F + low);
        q.x += wind.x * 0.12F * (0.3F + low);
        q.y += wind.y * 0.12F * (0.3F + low);
    }
    return q;
}

/** A point of the sheet as it stands: where, and which way its front looks. */
struct Placed {
    glm::vec3 at;
    glm::vec3 normal;
};

/** @brief A point with its piece flown off, when the sheet is scattered. */
Placed placed(const Shape& shape, glm::vec2 p)
{
    const glm::vec3 at = bent(shape, p);
    const glm::vec3 east = bent(shape, p + glm::vec2(0.004F, 0.0F)) - at;
    const glm::vec3 north = bent(shape, p + glm::vec2(0.0F, 0.004F)) - at;
    Placed found { .at = at, .normal = glm::normalize(glm::cross(east, north)) };
    if (shape.scatter <= 0.001F) {
        return found;
    }

    const glm::vec2 half(sheet.half_wide, sheet.half_high);
    const glm::vec2 tiles(sheet.tiles_across, sheet.tiles_down);
    const glm::vec2 tile = glm::min(glm::floor((p / half * 0.5F + 0.5F) * tiles), tiles - 1.0F);
    const glm::vec2 home = ((tile + 0.5F) / tiles * 2.0F - 1.0F) * half;

    const glm::vec3 scale(0.1031F, 0.1030F, 0.0973F);
    glm::vec3 chance = glm::fract(glm::vec3(home.x, home.y, home.x) * scale);
    chance += glm::dot(chance, glm::vec3(chance.y, chance.x, chance.z) + 33.33F);
    chance = glm::fract(glm::vec3(chance.x + chance.y, chance.x + chance.z, chance.y + chance.z)
        * glm::vec3(chance.z, chance.y, chance.x));

    const glm::vec3 middle = bent(shape, home);
    const glm::quat spin = glm::angleAxis(
        shape.scatter * 7.0F * (chance.z - 0.5F), glm::normalize(chance - 0.5F));
    const glm::vec3 spread(1.6F, 1.6F, 2.4F);
    const glm::vec3 thrown = glm::vec3(home * 0.8F, 0.0F) + (chance - 0.5F) * spread;
    const glm::vec3 fly = middle + shape.scatter * thrown;
    return { .at = fly + spin * (found.at - middle), .normal = spin * found.normal };
}

/** What one face's paint says this frame. */
struct Reading {
    std::vector<double> forward = std::vector<double>(limits.forward);
    std::vector<double> back = std::vector<double>(limits.back);
    std::array<std::optional<float>, inks.size()> under; ///< Height of each ink on the reading line
};

/**
 * @brief Take each face's numbers and pitches from its paint, where the sheet has put it.
 *
 * Orange and green are curves: across the canvas is which number, above or
 * below its middle is how much, turned negative where the sheet is folded
 * over and moved by as far as the paint has been lifted or let fall. A later
 * stroke covers an earlier one. The other inks are read by the line.
 */
std::array<Reading, 2> read(Piece& piece)
{
    constexpr float reach = 0.07F;
    std::array<Reading, 2> found;
    glm::vec2 across(std::numeric_limits<float>::max(), std::numeric_limits<float>::lowest());

    for (size_t side = 0; side < piece.faces.size(); ++side) {
        const float sign = side == 0 ? 1.0F : -1.0F;
        std::array<float, inks.size()> nearest;
        nearest.fill(reach);

        for (const Stroke& stroke : piece.faces[side].strokes) {
            const bool curve = stroke.ink == ink.orange || stroke.ink == ink.green;
            for (size_t i = 0; i < stroke.points.size(); i += 2) {
                const glm::vec2 point = stroke.points[i];
                const glm::vec2 p(sign * point.x * sheet.half_wide, point.y * sheet.half_high);
                const Placed here = placed(piece.shape, p);
                across = { std::min(across.x, here.at.x), std::max(across.y, here.at.x) };

                if (curve) {
                    Reading& face = found[side];
                    auto& numbers = stroke.ink == ink.orange ? face.forward : face.back;
                    const float along = (point.x - canvas.min.x) / canvas.width();
                    const size_t at = glm::clamp(along, 0.0F, 0.999F) * numbers.size();
                    numbers[at] = (point.y / canvas.max.y) * here.normal.z + (here.at.y - p.y);
                    continue;
                }
                const float away = std::abs(here.at.x - piece.shape.head);
                if (away < nearest[stroke.ink]) {
                    nearest[stroke.ink] = away;
                    found[side].under[stroke.ink] = here.at.y;
                }
            }
        }
    }
    if (across.y > across.x) {
        piece.painted = across;
    }
    return found;
}

/** @brief Scale the numbers so their sizes add to no more than @p most; what they add to. */
double bounded(std::vector<double>& numbers, double most)
{
    double sum = 0.0;
    for (const double n : numbers) {
        sum += std::abs(n);
    }
    if (sum > most) {
        for (double& n : numbers) {
            n *= most / sum;
        }
        sum = most;
    }
    return sum;
}

/**
 * @brief Write both filters' coefficients in place, so nothing ringing is lost,
 *        and name the pitches and rhythms.
 *
 * The feedback sizes add to less than one, which keeps a painted filter stable
 * whatever is painted or however the sheet is bent. With no orange paint the
 * grains pass through.
 */
void tune(Piece& piece)
{
    const float range = 0.4F + 1.4F * piece.range->value;
    const auto cycles = [range](float height) {
        return std::clamp(4.0 * std::exp2((height + 1.3F) * range), 2.0, 90.0);
    };
    auto found = read(piece);

    for (size_t side = 0; side < found.size(); ++side) {
        Reading& face = found[side];
        const double held_back = bounded(face.back, 0.95);
        if (bounded(face.forward, 1.0 - 0.7 * held_back) == 0.0) {
            face.forward[0] = 0.4;
        }
        const Filter& filter = piece.filters[side];
        std::ranges::copy(face.back, filter->edit_feedback_coefs().begin());
        std::ranges::copy(face.forward, filter->edit_feedforward_coefs().begin());
        filter->set_gain(5.0 * piece.loud->value);

        if (const auto yellow = face.under[ink.yellow]) {
            piece.pitch[2 * side] = cycles(*yellow);
        }
        if (const auto blue = face.under[ink.blue]) {
            piece.pitch[2 * side + 1] = cycles(*blue);
        }
        if (const auto white = face.under[ink.white]) {
            const float height = std::clamp(*white, -1.3F, 1.3F);
            const uint32_t samples = Config::get_sample_rate() * std::exp2(-height);
            piece.rhythm[side] = samples;
        }
    }
}

/** @brief How fast a reader reads now: the folds turn one round, melting slows all. */
double pace(const Memory& memory, size_t reader)
{
    const double own = reader == 1 ? 1.0 - 2.0 * memory.across : memory.ratio[reader];
    return own * (1.0 - 0.6 * memory.melt);
}

/**
 * @brief How far behind the present a reader is, moment by moment.
 *
 * It walks its stretch at its own pace and starts again, is thrown elsewhere
 * while the sheet is scattered, and sways in the wind.
 */
Kinesis::TimeMap lag_of(const std::shared_ptr<Piece>& piece, size_t reader,
    double base, double window)
{
    const double jump = get_uniform_random(0.0, 5.0);
    return Kinesis::TimeMap { .fn = [piece, reader, base, window, jump, walked = 0.0, last = -1.0](
                                        const double& t) mutable {
        Memory& memory = piece->memory;
        const double passed = last < 0.0 ? 0.0 : t - last;
        last = t;
        walked = std::fmod(walked + (1.0 - pace(memory, reader)) * passed, window);
        if (walked < 0.0) {
            walked += window;
        }
        memory.place[reader] = walked / window;

        const double further = reader == 1 ? 3.0 * memory.fold : 0.0;
        const double turns = (0.7 + 0.1 * reader) * t;
        const double sway = 0.15 * memory.wind * std::sin(glm::two_pi<double>() * turns);
        return base + further + walked + jump * memory.scatter + sway + 0.15;
    } };
}

/** @brief Give each reader its level: faded where its stretch starts again. */
void listen(Piece& piece, Kriya::TapSet& set, std::array<double, readers>& levels)
{
    const Memory& memory = piece.memory;
    const double brought = std::min(1.0, 3.0 * std::max<double>(memory.fold, memory.across));
    for (size_t i = 0; i < readers; ++i) {
        double aim = i == 0 ? 0.4 : (i == 1 ? 0.55 * brought : 0.3 * memory.crumple);
        if (std::abs(1.0 - pace(memory, i)) > 0.02) {
            const double fade = std::sin(std::numbers::pi * memory.place[i]);
            aim *= fade * fade;
        }
        levels[i] += (aim * memory.loud - levels[i]) * 0.35;
        set.level(i, levels[i]);
    }
}

/**
 * @brief Two clocks' grains, multiplied while a third, slower clock says so.
 *
 * Each clock takes the pitch the paint last named as it starts again, so a
 * grain keeps its pitch for as long as it lasts.
 */
std::shared_ptr<Nodes::Node> grains(const std::shared_ptr<Piece>& piece, size_t side,
    std::array<uint32_t, 3> periods)
{
    const size_t first = 2 * side;
    auto now = std::make_shared<std::array<double, 2>>(
        std::array<double, 2> { piece->pitch[first].load(), piece->pitch[first + 1].load() });
    auto clock_a = vega.Counter(periods[0]);
    auto clock_b = vega.Counter(periods[1]);
    auto clock_c = vega.Counter(periods[2]);
    clock_a->on_wrap([piece, now, first](const auto&) { (*now)[0] = piece->pitch[first]; });
    clock_b->on_wrap([piece, now, first](const auto&) { (*now)[1] = piece->pitch[first + 1]; });
    clock_c->on_wrap([piece, gate_clock = std::weak_ptr(clock_c), side](const auto&) {
        if (const auto own = gate_clock.lock()) {
            own->set_modulo(piece->rhythm[side]);
        }
    });
    auto grain_a = vega.Polynomial([now](double x) {
        const double t = x * 9.0;
        const double wave = std::sin(glm::two_pi<double>() * (*now)[0] * t);
        return t < 1.0 ? wave * (1.0 - t) * (1.0 - t) : 0.0;
    });
    auto grain_b = vega.Polynomial([now](double x) {
        const double t = x * 7.0;
        const double wave = std::sin(glm::two_pi<double>() * (*now)[1] * t);
        return t < 1.0 ? wave * (1.0 - t) * t * 4.0 : 0.0;
    });
    auto gate = vega.Logic(0.5);
    return std::make_shared<Nodes::CompositeOpNode<3>>(
        std::vector<std::shared_ptr<Nodes::Node>> {
            std::make_shared<Nodes::ChainNode>(clock_a, grain_a),
            std::make_shared<Nodes::ChainNode>(clock_b, grain_b),
            std::make_shared<Nodes::ChainNode>(clock_c, gate) },
        [](std::span<const double> in) {
            return in[2] > 0.5 ? 0.9 * in[0] * in[1] + 0.2 * in[0] : 0.35 * (in[0] + in[1]);
        });
}

/** @brief A stream of grains on one side, through a filter and kept from clipping. */
std::shared_ptr<Buffers::NodeBuffer> filtered(uint32_t channel,
    const std::shared_ptr<Nodes::Node>& source, const Filter& filter)
{
    auto buffer = vega.NodeBuffer(channel, 512, source) | Audio[channel];
    create_processor<Buffers::FilterProcessor>(buffer, filter);
    attach_quick_process([](const std::shared_ptr<Buffers::AudioBuffer>& block) {
        for (double& s : block->get_data()) {
            s = std::tanh(s);
        }
    },
        buffer);
    return buffer;
}

/**
 * @brief The front's stream on the left, kept and read back by the sheet, and
 *        the back's on the right.
 */
void make_sound(const std::shared_ptr<Piece>& piece)
{
    std::vector<double> feedback(limits.back + 1, 0.0);
    std::vector<double> forward(limits.forward, 0.0);
    feedback[0] = 1.0;
    forward[0] = 1.0;
    for (Filter& filter : piece->filters) {
        filter = vega.IIR(feedback, forward);
    }

    const auto left = filtered(0, grains(piece, 0, { 7001, 11003, 48017 }), piece->filters[0]);
    filtered(1, grains(piece, 1, { 5003, 9001, 40009 }), piece->filters[1]);

    auto ring = create_ring(16.0);
    make_persistent(record_into(ring, left));

    auto builder = create_tap_set_from_stream(ring);
    for (size_t i = 0; i < readers; ++i) {
        const bool cloud = i > 1;
        piece->memory.ratio[i] = cloud ? 0.25 * (2 + i % 7) : 1.0;
        const double base = cloud ? get_uniform_random(0.3, 3.5) : (i == 0 ? 0.6 : 1.0);
        const double window = cloud ? get_uniform_random(0.4, 2.0) : 2.0;
        builder.tap()
            .lag(lag_of(piece, i, base, window))
            .level(0.0)
            .on_channels({ 0, 1 });
    }
    auto& set = make_persistent(builder.start());
    schedule_metro(0.02, [piece, &set, levels = std::array<double, readers> {}]() mutable {
        listen(*piece, set, levels);
    },
        "readers");
}

/** @brief Move the sheet toward its controls, and tell the readers. */
void follow(Piece& piece)
{
    Shape& now = piece.shape;
    const glm::vec2 wind = (piece.wind->value - 0.5F) * 2.0F;
    const auto toward = [](float& value, float target, float share) {
        value += (target - value) * share;
    };

    toward(now.fold, piece.fold->value, sheet.follow);
    toward(now.across, piece.across->value, sheet.follow);
    toward(now.crumple, piece.crumple->value, sheet.follow);
    toward(now.melt, piece.melt->value, sheet.follow * 0.5F);
    if (piece.scatter->value && !piece.scattering) {
        piece.burst = 1.0F;
    }
    piece.scattering = piece.scatter->value;
    piece.burst *= 0.988F;
    toward(now.scatter, piece.burst, 0.045F);
    toward(now.wind_x, wind.x, sheet.follow);
    toward(now.wind_y, wind.y, sheet.follow);
    now.time += 1.0F / 60.0F;

    now.head += (piece.sweep->value - 0.5F) * 2.0F / 60.0F;
    if (now.head > piece.painted.y) {
        now.head = piece.painted.x;
    } else if (now.head < piece.painted.x) {
        now.head = piece.painted.y;
    }

    Memory& memory = piece.memory;
    memory.fold = now.fold;
    memory.across = now.across;
    memory.melt = now.melt;
    memory.crumple = now.crumple;
    memory.scatter = now.scatter;
    memory.wind = glm::length(glm::vec2(now.wind_x, now.wind_y));
    memory.loud = piece.loud->value;
}

/** @brief The held inks, and the wipes: each clears its face's paint and sets its controls back. */
void handle(Piece& piece)
{
    for (size_t side = 0; side < piece.faces.size(); ++side) {
        Face& face = piece.faces[side];
        for (size_t i = 0; i < inks.size(); ++i) {
            if (face.inks_held[i]->value) {
                piece.ink = i;
            }
        }
        if (!face.wipe->value) {
            continue;
        }
        if (!face.strokes.empty()) {
            face.strokes.clear();
            face.painted->write(face.painted->value + 1.0F);
        }
        if (side == 0) {
            piece.fold->write(0.0F);
            piece.across->write(0.0F);
            piece.melt->write(0.0F);
            piece.crumple->write(0.0F);
            piece.wind->write(glm::vec2(0.5F));
        }
    }
}

/** @brief Each frame: act, move, retune, and give both faces their shape. */
void tick(Piece& piece)
{
    handle(piece);
    follow(piece);
    tune(piece);
    for (size_t side = 0; side < piece.faces.size(); ++side) {
        Shape shape = piece.shape;
        shape.side = side == 0 ? 1.0F : -1.0F;
        piece.faces[side].mesh->get_render_processor()->set_push_constant_data(shape);
    }
}

/**
 * @brief Make one face: its panel image, its mesh in the window, and the way the
 *        pointer gets from the mesh back into the panel.
 */
void raise_face(const std::shared_ptr<Piece>& piece, size_t side,
    const std::shared_ptr<Core::Window>& window, Forma::Surface& room, Forma::PickImage& picking)
{
    const std::array<std::array<float, 4>, 2> grounds { {
        { 0.16F, 0.14F, 0.12F, 1.0F },
        { 0.03F, 0.06F, 0.12F, 1.0F },
    } };
    auto paper = Portal::Graphics::get_texture_manager().create_image_target({
        .width = sheet.width,
        .height = sheet.height,
        .format = Portal::Graphics::ImageFormat::RGBA8_SRGB,
        .clear_color = grounds[side],
        .continuous = true,
    });
    auto panel = Forma::create_surface(Forma::SurfaceConfig {
        .image = paper, .name = side == 0 ? "front" : "back" });

    Face& face = piece->faces[side];
    compose_paint(face, side);
    furnish(piece, side, panel);
    if (side == 0) {
        front(*piece, panel);
    } else {
        back(*piece, panel);
    }

    face.mesh = make_face(piece, window, paper);
    picking.add(face.mesh);

    const auto seen = picking.to_local(face.mesh, [piece] { return view(*piece); }, room.full());
    const auto worn = Forma::Element {}.with_bounds(room.full()).with_to_local(seen);
    if (!panel.route_input_from(room, room.layer().add(worn).id())) {
        MF_ERROR(Journal::Component::USER, Journal::Context::Runtime, "A face takes no input");
    }
}

}

/**
 * @brief A painted sheet with working controls on both sides, that is also an instrument.
 *
 * Each face sends a stream of grains through a filter of its own, the front to
 * the left and the back to the right. The paint is the filter and the grains:
 * orange and green strokes are the filter's numbers, yellow and blue set the
 * pitch of the grains and white how often they gather, where the line of light
 * crosses them. All of it is read where the sheet now holds it, so bending the
 * sheet bends the sound. The front's stream is also kept, and the sheet is
 * how it is read back: fold to bring in a voice from further back, fold over to
 * turn it round, crush it into a cloud, melt it to slow every reader, let wind
 * sway them, scatter them to other times. Paint on either face. Scroll or fold
 * to reach the back.
 */
void compose()
{
    auto window = create_window({ "Crumple", 1600, 900 });
    auto piece = store(std::make_shared<Piece>());

    auto room = Forma::create_surface({ .window = window, .name = "room" });
    auto picking = store(std::make_shared<Forma::PickImage>(800, 450));
    for (size_t side = 0; side < piece->faces.size(); ++side) {
        raise_face(piece, side, window, room, *picking);
    }

    make_sound(piece);
    room.each_frame("crumple", [piece] { tick(*piece); });
    on_scroll(window, [piece](double, double by) { piece->turn += by * 0.12F; });

    window->show();
}
