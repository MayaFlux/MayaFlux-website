#include "MayaFlux/MayaFlux.hpp"
#include "MayaFlux/SimulationIncludes.hpp"

#include "MayaFlux/Kinesis/Geometry2D.hpp"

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

using Pairs = std::vector<std::pair<uint32_t, uint32_t>>;

/** Sew two cells to each other, each able to hold four. */
void join(std::vector<glm::vec4>& links, uint32_t a, uint32_t b)
{
    const float to_a = a + 1;
    const float to_b = b + 1;
    int free_a = -1;
    int free_b = -1;
    for (int k = 3; k >= 0; --k) {
        free_a = links[a][k] == 0.0F ? k : free_a;
        free_b = links[b][k] == 0.0F ? k : free_b;
        if (links[a][k] == to_b) {
            return;
        }
    }
    if (a == b || free_a < 0 || free_b < 0) {
        return;
    }
    links[a][free_a] = to_b;
    links[b][free_b] = to_a;
}

/** A run along an edge of one piece: points about a cell apart, in table cells with y down. */
struct Run {
    uint32_t piece;
    std::vector<glm::vec2> points;
};

Run line(uint32_t piece, glm::vec2 from, glm::vec2 to)
{
    const std::vector<Kakshya::LineVertex> ends {
        { .position = glm::vec3(from, 0.0F) },
        { .position = glm::vec3(to, 0.0F) },
    };
    Run run { .piece = piece };
    const size_t count = std::max(2.0F, std::ceil(glm::distance(from, to)));
    for (const auto& vertex : Kinesis::reparameterize_by_arc_length(ends, count)) {
        run.points.emplace_back(vertex.position);
    }
    return run;
}

/** Angles as seen on the table, counter clockwise, though y runs down it. */
Run arc(uint32_t piece, glm::vec2 centre, float radius, float from, float to)
{
    const uint32_t count = std::ceil(std::abs(to - from) * radius);
    return { .piece = piece,
        .points = Kinesis::arc_path(centre, radius, radius, -from, -to, count) };
}

/** The table: which piece owns each cell, and who each cell is sewn to. */
struct Cloth {
    std::vector<uint32_t> piece = std::vector<uint32_t>(size_t { sheet.columns } * sheet.rows, 0);
    std::vector<Pairs> seams;
    std::map<uint32_t, std::shared_ptr<Kinesis::SpatialIndex3D>> members;
    std::map<uint32_t, std::vector<uint32_t>> cells_of;

    void cut(uint32_t id, const std::function<bool(glm::vec2)>& inside)
    {
        std::shared_ptr<Kinesis::SpatialIndex3D> index = Kinesis::make_spatial_index_3d(3.0F);
        for (uint32_t i = 0; i < piece.size(); ++i) {
            const glm::vec2 p(i % sheet.columns, i / sheet.columns);
            if (piece[i] == 0 && inside(p)) {
                piece[i] = id;
                index->insert(glm::vec3(p, 0.0F));
                cells_of[id].push_back(i);
            }
        }
        index->publish();
        members[id] = index;
    }

    /** The piece's own cells nearest each point of a run. */
    std::vector<uint32_t> walk(const Run& run) const
    {
        std::vector<uint32_t> found;
        for (const glm::vec2 p : run.points) {
            for (const auto& hit : members.at(run.piece)->k_nearest(glm::vec3(p, 0.0F), 1)) {
                const uint32_t cell = cells_of.at(run.piece)[hit.id];
                if (found.empty() || found.back() != cell) {
                    found.push_back(cell);
                }
            }
        }
        return found;
    }

    void sew(const Run& a, const Run& b)
    {
        auto longer = walk(a);
        auto shorter = walk(b);
        if (longer.empty() || shorter.empty()) {
            return;
        }
        if (longer.size() < shorter.size()) {
            std::swap(longer, shorter);
        }
        auto& seam = seams.emplace_back();
        const float span = std::max<size_t>(longer.size() - 1, 1);
        for (size_t i = 0; i < longer.size(); ++i) {
            const float along = i / span;
            seam.emplace_back(longer[i], shorter[std::lround(along * (shorter.size() - 1))]);
        }
    }
};

constexpr float pi = std::numbers::pi_v<float>;

std::function<bool(glm::vec2)> box(glm::vec2 from, glm::vec2 to)
{
    const std::array<glm::vec2, 4> corners { from, { to.x, from.y }, to, { from.x, to.y } };
    return Kinesis::polygon_bounds(corners);
}

/** Two long strips gathered round a small disc. */
Cloth flower()
{
    Cloth cloth;
    const glm::vec2 centre(210, 141);
    cloth.cut(1, Kinesis::circular_bounds(centre, 34.0F));
    cloth.cut(2, box({ 40, 30 }, { 380, 74 }));
    cloth.cut(3, box({ 40, 208 }, { 380, 252 }));
    cloth.sew(line(2, { 40, 74 }, { 380, 74 }), arc(1, centre, 33, pi, 0));
    cloth.sew(line(3, { 40, 208 }, { 380, 208 }), arc(1, centre, 33, pi, 2 * pi));
    cloth.sew(line(2, { 40, 74 }, { 40, 30 }), line(3, { 40, 208 }, { 40, 252 }));
    cloth.sew(line(2, { 380, 74 }, { 380, 30 }), line(3, { 380, 208 }, { 380, 252 }));
    return cloth;
}

/** A large disc with five wedges cut out and closed again. */
Cloth dome()
{
    Cloth cloth;
    const glm::vec2 centre(210, 141);
    const float radius = 125;
    const float half = 0.30F;
    const float inner = 16;

    auto shape = Kinesis::circular_bounds(centre, radius);
    const auto side = [&](float angle) {
        const glm::vec2 way(std::cos(angle), -std::sin(angle));
        return line(1, centre + inner * way, centre + radius * way);
    };
    for (int k = 0; k < 5; ++k) {
        const float middle = pi * 0.5F + k * 2 * pi / 5;
        const float outer = radius + 8;
        const float low = middle - half;
        const float high = middle + half;
        auto wedge = Kinesis::arc_path(centre, outer, outer, -low, -high, 12);
        const auto near = Kinesis::arc_path(centre, inner, inner, -high, -low, 4);
        wedge.insert(wedge.end(), near.begin(), near.end());
        shape = Kinesis::subtract_bounds(shape, Kinesis::polygon_bounds(wedge));
    }
    cloth.cut(1, shape);
    for (int k = 0; k < 5; ++k) {
        const float middle = pi * 0.5F + k * 2 * pi / 5;
        cloth.sew(side(middle - half), side(middle + half));
    }
    return cloth;
}

/** A sheet closed into a tube, one end gathered onto a disc and a frill on the other. */
Cloth vessel()
{
    Cloth cloth;
    const glm::vec2 lid(210, 36);
    cloth.cut(1, box({ 110, 72 }, { 310, 232 }));
    cloth.cut(2, Kinesis::circular_bounds(lid, 15.0F));
    cloth.cut(3, box({ 10, 246 }, { 410, 278 }));
    cloth.sew(line(1, { 110, 72 }, { 110, 232 }), line(1, { 310, 72 }, { 310, 232 }));
    cloth.sew(line(1, { 110, 72 }, { 310, 72 }), arc(2, lid, 14, -0.5F * pi, 1.5F * pi));
    cloth.sew(line(3, { 10, 246 }, { 410, 246 }), line(1, { 110, 232 }, { 310, 232 }));
    cloth.sew(line(3, { 10, 246 }, { 10, 278 }), line(3, { 410, 246 }, { 410, 278 }));
    return cloth;
}

/** Flat on the table, each piece a dye of its own, with a slight unevenness to fold to. */
std::vector<glm::mat4> laid_flat(const Cloth& cloth)
{
    const std::array<glm::vec3, 4> dyes {
        glm::vec3(0.0F),
        glm::vec3(0.75F, 0.08F, 0.06F),
        glm::vec3(0.04F, 0.14F, 0.52F),
        glm::vec3(0.86F, 0.50F, 0.06F),
    };

    std::vector<glm::mat4> cells;
    cells.reserve(cloth.piece.size());
    for (uint32_t i = 0; i < cloth.piece.size(); ++i) {
        const float x = i % sheet.columns;
        const float y = i / sheet.columns;
        const uint32_t piece = cloth.piece[i];
        const float grain = Kinesis::Stochastic::hashed_unit(i) - 0.5F;
        const float bow = 7.0F * std::sin(x * 0.021F + piece) * std::cos(y * 0.027F);
        cells.emplace_back(
            glm::vec4(x - sheet.columns * 0.5F, sheet.rows * 0.5F - y,
                piece ? bow + 0.3F * grain : 0.0F, piece),
            glm::vec4(0.0F),
            glm::vec4(dyes[piece], 1.0F),
            glm::vec4(0.0F));
    }
    return cells;
}

/**
 * @brief 1 a gathered flower, 2 a disc with wedges closed, 3 a vessel. R lays it flat again.
 *
 * Flat pieces are sewn seam by seam and settle into whatever their disagreeing edges allow.
 * The needle joins a few cells of the open seam each cycle. Fly with W A S D and Q E, turn with
 * the right button.
 */
void compose()
{
    auto window = create_window({ "Cut and sewn", 1280, 720 });

    auto& studies = make_persistent(std::vector<Cloth> { flower(), dome(), vessel() });
    auto& links = make_persistent(std::vector<glm::vec4>(size_t { sheet.columns } * sheet.rows));
    auto& pending = make_persistent(std::deque<std::pair<uint32_t, uint32_t>> {});
    auto& study = make_persistent(size_t {});
    auto& generation = make_persistent(0U);
    auto& running = make_persistent(false);
    static std::atomic<int> wanted { -1 };

    auto grid = vega.evolve(
        Grid::GridConfig {
            .width = sheet.columns,
            .height = sheet.rows,
            .rule = { .state = Kakshya::GpuDataFormat::MAT4_F32, .shader = "sewn.comp.spv" },
            .emit = { .state = Kakshya::GpuDataFormat::MAT4_F32, .shader = "sewn_emit.comp.spv" },
            .extent = sheet.half_width,
            .point_size = 8.0F,
        },
        { .target_window = window });

    const auto wire = [&](std::shared_ptr<Step> step) {
        step->set_step_predicate([&] { return running; });
        step->add_binding("links", { 0, 2 });
        step->feed("links", [&] { return Kakshya::DataVariant(links); });
    };
    wire(grid->step_processor());

    const auto lay = [&, grid](size_t which) {
        study = which;
        std::ranges::fill(links, glm::vec4(0.0F));
        pending.clear();
        const auto cells = laid_flat(studies[which]);
        grid->seed_state(cells.data(), grid->get_state_bytes());

        const unsigned mine = ++generation;
        Kriya::EventChain chain(get_scheduler(), "seams_" + std::to_string(mine),
            Vruta::ProcessingToken::FRAME_ACCURATE);
        double wait = 1.2;
        for (const auto& seam : studies[which].seams) {
            chain.then(
                [&, mine, seam] {
                    if (mine == generation) {
                        pending.insert(pending.end(), seam.begin(), seam.end());
                    }
                },
                wait);
            wait = 1.6;
        }
        chain.start();
    };
    lay(0);

    for (uint32_t more = 1; more < sheet.steps_per_frame; ++more) {
        wire(create_processor<Step>(grid, "sewn.comp.spv"));
    }

    attach_quick_process(
        [&, lay](const std::shared_ptr<Buffers::VKBuffer>&) {
            if (const int which = wanted.exchange(-1); which >= 0) {
                lay(which);
                return;
            }
            for (int k = 0; k < 4 && !pending.empty(); ++k) {
                join(links, pending.front().first, pending.front().second);
                pending.pop_front();
            }
        },
        grid);
    running = true;

    bind_fly_preset(window, grid->get_render_processor(), {
        .initial_eye = glm::vec3(0.0F, 0.0F, 3.4F),
        .fov_radians = 0.75F,
        .near_plane = 0.05F,
        .move_speed = 1.0F,
    });

    on_key_pressed(window, IO::Keys::N1, [] { wanted = 0; });
    on_key_pressed(window, IO::Keys::N2, [] { wanted = 1; });
    on_key_pressed(window, IO::Keys::N3, [] { wanted = 2; });
    on_key_pressed(window, IO::Keys::R, [&] { wanted = study; });

    window->show();
}
