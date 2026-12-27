#include "MayaFlux/MayaFlux.hpp"
#include "MayaFlux/SimulationIncludes.hpp"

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

using Chart = Nodes::Network::RewriteOperator;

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

/** A place the hook was asked to go. A beginning lifts the yarn and starts again there. */
struct Waypoint {
    glm::vec3 at {};
    bool begins {};
};

using Path = Memory::RingBuffer<Waypoint,
    Memory::FixedStorage<Waypoint, 4096>, Memory::LockFreePolicy>;

/**
 * Cloth worked by a hook. It follows the path at a stitch's pace, reads what kind of stitch comes
 * next from a chart that rewrites itself each time it is used up, and hooks into what it passes.
 */
struct Yarn {
    static constexpr uint32_t wide = 20;
    static constexpr uint32_t long_rows = 13;
    static constexpr uint32_t sections = long_rows * sheet.columns;
    static constexpr float reach = 20.0F;
    static constexpr float hooking = 9.0F;
    static constexpr uint32_t too_recent = 36;
    static constexpr uint32_t per_symbol = 10;

    std::vector<glm::vec4> made = std::vector<glm::vec4>(size_t { sheet.columns } * sheet.rows);
    std::vector<glm::vec4> links = std::vector<glm::vec4>(size_t { sheet.columns } * sheet.rows);
    std::vector<std::shared_ptr<Chart>> charts;
    std::unique_ptr<Kinesis::SpatialIndex3D> near;
    std::vector<uint32_t> cell_of;
    size_t chart {};
    size_t symbol {};
    uint32_t next {};
    uint32_t indexed {};
    std::optional<Waypoint> heading;
    glm::vec3 last {};
    glm::vec3 across {};
    bool fresh { true };

    static uint32_t cell(uint32_t section, uint32_t k)
    {
        return (section / sheet.columns * wide + k) * sheet.columns + section % sheet.columns;
    }

    void clear()
    {
        std::ranges::fill(made, glm::vec4(0.0F));
        std::ranges::fill(links, glm::vec4(0.0F));
        near = Kinesis::make_spatial_index_3d(reach);
        cell_of.clear();
        next = indexed = 0;
        heading.reset();
        choose(chart);
        across = glm::vec3(0.0F);
        fresh = true;
    }

    void choose(size_t which)
    {
        chart = which;
        symbol = 0;
        std::ignore = charts[chart]->restore_axiom();
    }

    /** 0 plain, 1 increase, 2 decrease. The chart grows when its word runs out. */
    int stitch()
    {
        const size_t at = next / per_symbol;
        auto word = charts[chart]->draft_word();
        if (at - symbol >= word->symbols.size()) {
            symbol = at;
            std::ignore = charts[chart]->rewrite(1);
            word = charts[chart]->draft_word();
        }
        const auto id = word->symbols[(at - symbol) % word->symbols.size()].id;
        return id == 'I' ? 1 : (id == 'D' ? 2 : 0);
    }

    /** Work up to this many stitches toward where the hook was asked to go. */
    void work(Path& path, int stitches, const std::function<void(const Waypoint&)>& drawn)
    {
        while (stitches > 0 && next < sections) {
            if (!heading) {
                heading = path.pop();
                if (!heading) {
                    break;
                }
                drawn(*heading);
                if (heading->begins) {
                    next += next > 0 ? 6 : 0;
                    last = heading->at;
                    across = glm::vec3(0.0F);
                    fresh = true;
                    heading.reset();
                    continue;
                }
            }
            if (glm::distance(heading->at, last) < 1.0F) {
                heading.reset();
                continue;
            }
            const glm::vec3 way = glm::normalize(heading->at - last);
            last += way;
            lay(way);
            --stitches;
        }
    }

    std::optional<uint32_t> nearest(glm::vec3 p) const
    {
        std::optional<uint32_t> best;
        float closest = reach * reach;
        for (const auto& hit : near->within_radius(p, reach)) {
            if (hit.distance_sq < closest) {
                closest = hit.distance_sq;
                best = cell_of[hit.id];
            }
        }
        return best;
    }

    /** Let stitches old enough to be hooked into be found. */
    void remember()
    {
        bool added = false;
        for (; indexed + too_recent < next; ++indexed) {
            for (uint32_t k : { 0U, wide / 2, wide - 1 }) {
                const uint32_t c = cell(indexed, k);
                if (made[c].w > 0.0F) {
                    near->insert(glm::vec3(made[c]));
                    cell_of.push_back(c);
                    added = true;
                }
            }
        }
        if (added) {
            near->publish();
        }
    }

    /** The middle of the stitch a cell belongs to. */
    glm::vec3 middle(uint32_t c) const
    {
        const uint32_t row = c / sheet.columns;
        const uint32_t section = row / wide * sheet.columns + c % sheet.columns;
        return glm::vec3(made[cell(section, wide / 2)]);
    }

    void lay(glm::vec3 way)
    {
        const auto old = nearest(last);
        glm::vec3 want = old ? last - middle(*old) : glm::cross(way, glm::vec3(0.0F, 0.0F, 1.0F));
        want -= way * glm::dot(want, way);
        if (glm::length(want) < 1.0F) {
            want = glm::length(across) > 0.0F ? across : glm::vec3(1.0F, 0.0F, 0.0F);
        }
        want = glm::normalize(want);
        if (glm::length(across) > 0.0F) {
            want = glm::dot(want, across) < 0.0F ? -want : want;
            across = glm::normalize(glm::mix(across, want, 0.1F));
        } else {
            across = want;
        }

        const int kind = stitch();
        const float code = (next / sheet.columns + 1) * 4 + kind;
        for (uint32_t k = 0; k < wide; ++k) {
            const uint32_t c = cell(next, k);
            const float out = k - 0.5F * (wide - 1);
            made[c] = glm::vec4(last + across * out, code);
            links[c] = glm::vec4(0.0F);
            if (!fresh && next > 0 && next % sheet.columns == 0) {
                join(links, c, cell(next - 1, k));
            }
        }
        const uint32_t edge = cell(next, 0);
        const auto other = nearest(glm::vec3(made[edge]));
        if (other && glm::distance(glm::vec3(made[edge]), glm::vec3(made[*other])) < hooking) {
            join(links, edge, *other);
        }
        fresh = false;
        ++next;
    }
};

/**
 * @brief 1 crochet by hand, 2 pins the yarn finds its own way between. R starts over.
 *
 * In 1, drag to work cloth over the table. In 2, click to drop pins. Hold Shift and move up or
 * down to lift the hook. Z, X and C choose the chart: plain, frills that deepen, a cup that closes.
 * M, G and K choose how pins are joined. Fly with W A S D and Q E, turn with the right button.
 *
 * The charts are words of stitches that rewrite themselves: P plain, I increase, D decrease. The
 * topology node decides which pins are joined, and the yarn works each new joint. Everything that
 * changes the cloth happens on the needle, a few stitches each cycle.
 */
void compose()
{
    auto window = create_window({ "Crochet", 1280, 720 });

    static const float cell_size = 2.0F * sheet.half_width / sheet.columns;
    static Path path;
    static Path dropped;
    static std::atomic<int> wanted { -1 };
    static std::atomic<int> chart_wanted { -1 };
    static std::atomic<int> graph_wanted { -1 };

    auto& yarn = make_persistent(Yarn {});
    auto& hook = make_persistent(glm::vec3(0.0F, 0.0F, 6.0F));
    auto& pinning = make_persistent(false);
    auto& running = make_persistent(false);

    auto relation = vega.RelationNetwork();
    const auto chart = [&](std::string_view axiom, char from, std::string_view to,
                           std::string_view more) {
        auto rewrite = relation->add<Chart>(Chart::Config {
            .axiom = Chart::symbols_from_text(axiom),
            .max_word_length = 2048,
            .max_generations = 64,
        });
        rewrite->replace('P', to);
        rewrite->replace(from, more);
        yarn.charts.push_back(rewrite);
    };
    chart("P", 'P', "PP", "PP");
    chart("PPI", 'I', "PI", "II");
    chart("PPD", 'D', "PD", "DD");

    auto grid = vega.evolve(
        Grid::GridConfig {
            .width = sheet.columns,
            .height = sheet.rows,
            .rule = { .state = Kakshya::GpuDataFormat::MAT4_F32, .shader = "crochet.comp.spv" },
            .emit = { .state = Kakshya::GpuDataFormat::MAT4_F32,
                .shader = "crochet_emit.comp.spv" },
            .extent = sheet.half_width,
            .point_size = 8.0F,
        },
        { .target_window = window });

    const auto wire = [&](std::shared_ptr<Step> step) {
        step->set_step_predicate([&] { return running; });
        step->add_binding("made", { 0, 2 });
        step->feed("made", [&] { return Kakshya::DataVariant(yarn.made); });
        step->add_binding("links", { 0, 3 });
        step->feed("links", [&] { return Kakshya::DataVariant(yarn.links); });
    };
    wire(grid->step_processor());

    const auto bare = [grid] {
        const std::vector<glm::mat4> cells(size_t { sheet.columns } * sheet.rows, glm::mat4(0.0F));
        grid->seed_state(cells.data(), grid->get_state_bytes());
    };
    yarn.clear();
    bare();

    for (uint32_t more = 1; more < sheet.steps_per_frame; ++more) {
        wire(create_processor<Step>(grid, "crochet.comp.spv"));
    }

    std::vector<PointVertex> dots;
    for (int y = -128; y <= 128; y += 16) {
        for (int x = -208; x <= 208; x += 16) {
            dots.push_back({ .position = cell_size * glm::vec3(x, y, 0.0F),
                .color = glm::vec4(0.34F), .size = 3.0F });
        }
    }
    auto ground = vega.PointCollectionNode() | Graphics;
    auto tool = vega.LineSegmentsNode() | Graphics;
    auto stroke = vega.PathGeneratorNode(
        Kinesis::InterpolationMode::CATMULL_ROM, 4, 256) | Graphics;
    ground->set_points(dots);

    const auto show_hook = [tool](glm::vec3 p) {
        const auto lit = [](glm::vec3 at, float light) {
            return LineVertex { .position = at, .color = glm::vec4(glm::vec3(light), 1.0F),
                .thickness = 0.3F };
        };
        const glm::vec3 at = cell_size * p;
        const glm::vec3 below(at.x, at.y, 0.0F);
        const auto ring = [&](glm::vec3 centre, float light) {
            const auto round = Kinesis::generate_circle(centre, 7.0F * cell_size, 32);
            for (size_t k = 0; k + 1 < round.size(); ++k) {
                tool->add_line(lit(round[k], light), lit(round[k + 1], light));
            }
        };
        tool->clear_segments();
        ring(at, 0.95F);
        ring(below, 0.34F);
        tool->add_line(lit(below, 0.34F), lit(at, 1.0F));
    };

    const auto draw_stroke = [&, stroke](const Waypoint& to) {
        if (pinning) {
            return;
        }
        if (to.begins) {
            stroke->clear_path();
        }
        stroke->draw_to({ .position = cell_size * to.at,
            .color = glm::vec4(0.55F, 0.55F, 0.6F, 1.0F), .thickness = 0.2F });
    };

    auto routes = vega.TopologyGeneratorNode(
        Kinesis::ProximityMode::MINIMUM_SPANNING_TREE, true, 128);
    auto pins = vega.PointCollectionNode() | Graphics;
    auto& worked = make_persistent(std::vector<std::pair<glm::vec3, glm::vec3>> {});

    const auto follow_routes = [&, routes] {
        const auto points = routes->get_points();
        for (const auto& [i, j] : routes->get_connections()) {
            const glm::vec3 a = points[i].position;
            const glm::vec3 b = points[j].position;
            const bool done = std::ranges::any_of(worked, [&](const auto& w) {
                return (w.first == a && w.second == b) || (w.first == b && w.second == a);
            });
            if (!done) {
                worked.emplace_back(a, b);
                std::ignore = path.push({ a, true });
                std::ignore = path.push({ b });
            }
        }
    };

    attach_quick_process(
        [&, bare, show_hook, draw_stroke, follow_routes, stroke, pins, routes](
            const std::shared_ptr<Buffers::VKBuffer>&) {
            if (const int which = wanted.exchange(-1); which >= 0) {
                pinning = which == 1;
                while (path.pop()) { }
                while (dropped.pop()) { }
                yarn.clear();
                bare();
                stroke->clear_path();
                pins->clear_points();
                routes->clear();
                worked.clear();
                return;
            }
            if (const int which = chart_wanted.exchange(-1); which >= 0) {
                yarn.choose(which);
            }
            if (const int which = graph_wanted.exchange(-1); which >= 0) {
                const std::array graphs {
                    Kinesis::ProximityMode::MINIMUM_SPANNING_TREE,
                    Kinesis::ProximityMode::GABRIEL_GRAPH,
                    Kinesis::ProximityMode::K_NEAREST,
                };
                routes->set_connection_mode(graphs[which]);
                routes->regenerate_topology();
                follow_routes();
            }
            while (const auto pin = dropped.pop()) {
                routes->add_point({ .position = pin->at });
                pins->add_point({ .position = cell_size * pin->at,
                    .color = glm::vec4(1.0F, 0.95F, 0.8F, 1.0F), .size = 10.0F });
                follow_routes();
            }
            yarn.remember();
            yarn.work(path, 5, draw_stroke);
            show_hook(hook);
        },
        grid);
    running = true;

    const auto plain = [&](const auto& node, Portal::Graphics::PrimitiveTopology topology) {
        auto buffer = vega.GeometryBuffer(node) | Graphics;
        buffer->setup_rendering({ .target_window = window, .topology = topology });
        return buffer->get_render_processor();
    };
    const std::array overlays {
        plain(ground, Portal::Graphics::PrimitiveTopology::POINT_LIST),
        plain(tool, Portal::Graphics::PrimitiveTopology::LINE_LIST),
        plain(stroke, Portal::Graphics::PrimitiveTopology::LINE_STRIP),
        plain(pins, Portal::Graphics::PrimitiveTopology::POINT_LIST),
    };

    const float tilt = glm::radians(70.0F);
    const auto eye = bind_fly_preset(window, grid->get_render_processor(), {
        .initial_eye = 3.0F * glm::vec3(0.0F, -std::cos(tilt), std::sin(tilt)),
        .fov_radians = 0.75F,
        .near_plane = 0.05F,
        .move_speed = 1.0F,
    });
    const auto view = [eye] {
        const auto [placement, frustum] = eye.first->read();
        return Kinesis::view_from_frustum(placement, frustum, 16.0F / 9.0F);
    };
    for (const auto& overlay : overlays) {
        overlay->set_view_transform_source(view, true, Portal::Graphics::CullMode::NONE);
    }

    auto& held = make_persistent(false);
    auto& lifting = make_persistent(false);
    auto& pointer_y = make_persistent(0.0);

    const auto aim = [&, window, view](double x, double y, float height) {
        const auto& state = window->get_state();
        const auto ray = Kinesis::screen_to_ray(
            x, y, state.current_width, state.current_height, view());
        const auto along = Kinesis::ray_plane_parameter(
            ray, { 0.0F, 0.0F, height * cell_size }, { 0.0F, 0.0F, 1.0F });
        if (!along) {
            return hook;
        }
        const glm::vec3 p = (ray.origin + *along * ray.direction) / cell_size;
        return glm::vec3(p.x, p.y, height);
    };

    const auto follow = [&, aim](double x, double y) {
        if (lifting) {
            const float rise = 0.6 * (pointer_y - y);
            hook.z = glm::clamp(hook.z + rise, 6.0F, 170.0F);
        } else {
            hook = aim(x, y, hook.z);
        }
        pointer_y = y;
        if (held) {
            std::ignore = path.push({ hook });
        }
    };

    on_mouse_move(window, follow);
    on_mouse_pressed(window, IO::MouseButtons::Left, [&, follow](double x, double y) {
        pointer_y = y;
        follow(x, y);
        if (pinning) {
            std::ignore = dropped.push({ hook });
            return;
        }
        std::ignore = path.push({ hook, true });
        held = true;
    });
    on_mouse_released(window, IO::MouseButtons::Left, [&](double, double) { held = false; });
    for (auto shift : { IO::Keys::LShift, IO::Keys::RShift }) {
        on_key_pressed(window, shift, [&] { lifting = true; });
        on_key_released(window, shift, [&] { lifting = false; });
    }

    on_key_pressed(window, IO::Keys::N1, [] { wanted = 0; });
    on_key_pressed(window, IO::Keys::N2, [] { wanted = 1; });
    on_key_pressed(window, IO::Keys::R, [&] { wanted = pinning ? 1 : 0; });
    on_key_pressed(window, IO::Keys::Z, [] { chart_wanted = 0; });
    on_key_pressed(window, IO::Keys::X, [] { chart_wanted = 1; });
    on_key_pressed(window, IO::Keys::C, [] { chart_wanted = 2; });
    on_key_pressed(window, IO::Keys::M, [] { graph_wanted = 0; });
    on_key_pressed(window, IO::Keys::G, [] { graph_wanted = 1; });
    on_key_pressed(window, IO::Keys::K, [] { graph_wanted = 2; });

    window->show();
}
