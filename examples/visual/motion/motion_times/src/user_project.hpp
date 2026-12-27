#pragma once

#include "MayaFlux/MayaFlux.hpp"

void settings()
{
}

namespace {

/** @brief The arms and how they are built. */
constexpr struct {
    size_t arms = 5;
    size_t segments = 9;
    size_t most = 12;
    size_t turn_over_every = 3;
    size_t joints = 1 + arms * segments;
    float segment = 0.13F;
} rig;

/** @brief When things happen. */
constexpr struct {
    double grown_at = 14.0;
    double move_start = 1000.0;
    double parting_seconds = 4.0;
    double first_age = 0.6;
    float unfocused = 0.55F;
} story;

/** @brief How fast and which way time is read. */
constexpr struct {
    float step = 1.6F;
    float slowest = 0.25F;
    float fastest = 4.0F;
    double backward = -1.5;
} reading;

using Palette = std::vector<glm::mat4>;

size_t joint_of(size_t arm, size_t s) { return 1 + arm * rig.segments + s; }

glm::mat4 turned(float angle, const glm::vec3& about)
{
    return glm::rotate(glm::mat4(1.0F), angle, about);
}

glm::mat4 moved(const glm::vec3& by) { return glm::translate(glm::mat4(1.0F), by); }

glm::mat4 sized(const glm::vec3& by) { return glm::scale(glm::mat4(1.0F), by); }

glm::mat4 heading(size_t arm)
{
    const float share = float(arm) / rig.arms;
    return turned(glm::two_pi<float>() * share, { 0, 1, 0 });
}

/** The body as bound: its vertices, triangles and skin. */
struct Authored {
    std::vector<Kakshya::MeshVertex> vertices;
    std::vector<uint32_t> indices;
    Kakshya::MeshSkin skin;
};

/** Adds one beaded, flattened arm along its heading, coloured from hub to tip. */
void author_arm(size_t arm, Authored& body)
{
    constexpr size_t rings = rig.segments * 8;
    constexpr uint32_t around = 20;
    constexpr float reach = rig.segment * rig.segments, girth = 0.115F, taper = 0.65F;
    constexpr float bead = 0.22F, flat = 0.72F, lean = 0.12F;
    const glm::vec3 hub(0.10F, 0.05F, 0.09F), bone(0.75F, 0.62F, 0.45F);
    const glm::vec3 tip(0.62F, 0.09F, 0.07F), belly(0.55F, 0.20F, 0.16F);

    std::vector<glm::vec3> path(rings + 1);
    for (size_t r = 0; r <= rings; ++r) {
        path[r] = { reach * r / rings, 0.0F, 0.0F };
    }
    auto tube = vega.MeshWriterNode();
    tube->set_mesh(Kinesis::generate_tube(path, [](float t) {
        const float beads = 1.0F + bead * std::cos(glm::two_pi<float>() * t * rig.segments);
        return girth * std::pow(1.0F - t, taper) * beads + 0.002F;
    }, around));

    const glm::mat4 turn = heading(arm);
    const uint32_t base = body.vertices.size();
    for (const uint32_t index : tube->get_mesh_indices()) {
        body.indices.push_back(base + index);
    }

    for (auto vertex : tube->get_mesh_vertices()) {
        const float t = vertex.uv.y;
        const glm::vec3 out = vertex.normal;
        const glm::vec3 spot(vertex.position.x, vertex.position.y * flat, vertex.position.z);

        glm::vec3 colour = glm::mix(hub, bone, glm::smoothstep(0.02F, 0.55F, t));
        colour = glm::mix(colour, tip, glm::smoothstep(0.62F, 0.95F, t));
        colour = glm::mix(colour, belly, glm::smoothstep(0.2F, -0.6F, out.y));
        vertex.color = glm::vec4(colour, 1.0F);
        vertex.position = turn * glm::vec4(spot, 1.0F);
        vertex.normal = glm::mat3(turn) * glm::normalize(glm::vec3(lean, out.y, out.z));

        const float along = t * reach / rig.segment;
        const size_t lower = std::min<size_t>(along, rig.segments - 1);
        const size_t upper = std::min(lower + 1, rig.segments - 1);
        const float share = std::clamp(along - lower, 0.0F, 1.0F);
        const std::array<std::pair<uint32_t, float>, 2> held { {
            { joint_of(arm, lower), 1.0F - share },
            { joint_of(arm, upper), share },
        } };
        body.skin.add_vertex(held);
        body.vertices.push_back(vertex);
    }
}

/** The whole body: five arms from one hub. */
Authored author_body()
{
    Authored body;
    body.skin.inverse_bind.emplace_back(1.0F);
    for (size_t arm = 0; arm < rig.arms; ++arm) {
        for (size_t s = 0; s < rig.segments; ++s) {
            const glm::mat4 bound = heading(arm) * moved({ rig.segment * s, 0, 0 });
            body.skin.inverse_bind.push_back(glm::inverse(bound));
        }
    }
    for (size_t arm = 0; arm < rig.arms; ++arm) {
        author_arm(arm, body);
    }
    return body;
}

/** What makes one body unlike another, drawn once from its seed. */
struct Lineage {
    using PerArm = std::array<float, rig.arms>;

    PerArm onset {}, reach {}, girth {}, curl {}, sweep {}, phase {};
    float tempo {}, wave {}, field {};

    static Lineage drawn(uint64_t seed)
    {
        Kinesis::Stochastic::Stochastic draw(Kinesis::Stochastic::Algorithm::UNIFORM, seed);
        Lineage made;
        for (size_t a = 0; a < rig.arms; ++a) {
            made.onset[a] = draw(0.0, 0.3);
            made.reach[a] = draw(0.65, 1.35);
            made.girth[a] = draw(0.7, 1.3);
            made.curl[a] = draw(-0.22, 0.3);
            made.sweep[a] = draw(-0.14, 0.14);
            made.phase[a] = draw(0.0, 1.0);
        }
        made.tempo = draw(0.25, 0.6);
        made.wave = draw(0.07, 0.19);
        made.field = draw(0.0, 100.0);
        return made;
    }

    /** Part way from one to another, for a copy easing away from what it was copied from. */
    static Lineage between(const Lineage& from, Lineage to, float along)
    {
        for (auto part : { &Lineage::onset, &Lineage::reach, &Lineage::girth,
                 &Lineage::curl, &Lineage::sweep, &Lineage::phase }) {
            for (size_t a = 0; a < rig.arms; ++a) {
                (to.*part)[a] = glm::mix((from.*part)[a], (to.*part)[a], along);
            }
        }
        for (auto part : { &Lineage::tempo, &Lineage::wave, &Lineage::field }) {
            to.*part = glm::mix(from.*part, to.*part, along);
        }
        return to;
    }
};

/** How far each part of a body has grown, and the shape it grew into. */
struct Anatomy {
    std::array<std::array<float, rig.segments>, rig.arms> born {};
    Lineage::PerArm reach {}, girth {}, curl {}, sweep {};
};

/** The fixed field every body reads, asked at any point in any order. */
float field(double x, double y, double z)
{
    static const Kinesis::Stochastic::Stochastic noise(Kinesis::Stochastic::Algorithm::PERLIN, 11);
    return noise.at(x, y, z) * 2.0;
}

/** Growth at an age from 0 to 1, after having travelled back this far in growth. */
Anatomy grown(const Lineage& line, double age, double returned)
{
    constexpr float longer = 0.55F, thicker = 0.45F, curled = 0.3F, swept = 0.22F;
    constexpr float gap = 0.072F, before = 0.06F, after = 0.12F;
    constexpr double drift_rate = 1.7, arm_apart = 3.1;
    constexpr double of_reach = 0.3, of_girth = 7.7, of_curl = 13.9, of_sweep = 21.3;
    const double drift = returned * drift_rate;

    Anatomy out;
    for (size_t a = 0; a < rig.arms; ++a) {
        const double at = line.field + a * arm_apart;
        out.reach[a] = line.reach[a] * (1.0F + longer * field(at, drift, of_reach));
        out.girth[a] = line.girth[a] * (1.0F + thicker * field(at, drift, of_girth));
        out.curl[a] = line.curl[a] + curled * field(at, drift, of_curl);
        out.sweep[a] = line.sweep[a] + swept * field(at, drift, of_sweep);
        for (size_t s = 0; s < rig.segments; ++s) {
            const float starts = line.onset[a] + gap * s;
            out.born[a][s] = glm::smoothstep(starts - before, starts + after, float(age));
        }
    }
    return out;
}

/** The joint palette at a moment of movement, after having travelled back this far in it. */
Palette posed(const Lineage& line, const Anatomy& body, const Kakshya::MeshSkin& skin,
    double moment, double returned)
{
    /** @brief How far an arm lifts, roams and turns. */
    constexpr struct {
        float lift = 0.07F;
        float roam = 0.5F;
        float pitch_wave = 0.26F;
        float pitch_stray = 0.3F;
        float yaw_wave = 0.14F;
        float yaw_stray = 0.26F;
    } sway;

    /** @brief How fast it wanders and what it remembers. */
    constexpr struct {
        double remembered = 0.09;
        double roam_rate = 0.11;
        double roam_memory = 0.6;
        double stray_memory = 0.8;
        double pitch_rate = 0.23;
        double yaw_rate = 0.19;
    } drift;

    /** @brief How far apart arms and joints are in time. */
    constexpr struct {
        double arm_apart = 5.3;
        double joint_apart = 0.17;
        double yaw_apart = 40.0;
        double yaw_beat = 0.5;
        double yaw_lag = 1.7;
    } offset;

    Palette palette(rig.joints, glm::mat4(1.0F));
    const double beat = moment * line.tempo + returned * drift.remembered;
    const float bob = sway.lift * std::sin(glm::two_pi<double>() * beat);
    const float facing = sway.roam * field(line.field, moment * drift.roam_rate, returned * drift.roam_memory);
    const glm::mat4 root = moved({ 0, bob, 0 }) * turned(facing, { 0, 1, 0 });
    palette[0] = root * sized(glm::vec3(body.born[0][0])) * skin.inverse_bind[0];

    for (size_t a = 0; a < rig.arms; ++a) {
        glm::mat4 world = root * heading(a);
        for (size_t s = 0; s < rig.segments; ++s) {
            const size_t j = joint_of(a, s);
            const double travel = glm::two_pi<double>()
                * (beat + line.phase[a] - line.wave * double(s));
            const double at = line.field + a * offset.arm_apart + s * offset.joint_apart;
            const double back = returned * drift.stray_memory;
            const float stray = field(at, moment * drift.pitch_rate, back);
            const float twist = field(at, moment * drift.yaw_rate + offset.yaw_apart, back);
            const float pitch = body.curl[a]
                + sway.pitch_wave * float(std::sin(travel)) + sway.pitch_stray * stray;
            const float yaw = body.sweep[a]
                + sway.yaw_wave * float(std::sin(travel * offset.yaw_beat + offset.yaw_lag)) + sway.yaw_stray * twist;
            const float born = body.born[a][s];
            const float length = s == 0 ? 0.0F : rig.segment * body.reach[a] * born;
            const float thick = body.girth[a] * born;

            world = world * moved({ length, 0, 0 })
                * turned(yaw, { 0, 1, 0 }) * turned(pitch, { 0, 0, 1 });
            palette[j] = world * sized({ born, thick, thick }) * skin.inverse_bind[j];
        }
    }
    return palette;
}

/** A course whose every frame is computed for wherever it stands, and handed to a sink. */
template <typename Frame>
Kriya::CourseRoute<Frame> computed(
    double out, std::function<Frame(double)> make, Kriya::FrameSink<Frame> sink)
{
    return {
        .course = { .speed = 0.0, .in = 0.0, .out = out, .edge = Kriya::CourseEdge::Hold },
        .selector = [make = std::move(make)](const Kriya::FrameContext& context, auto& into) {
            into.push_back({ .frame = std::make_shared<const Frame>(make(context.course->time())),
                .weight = 1.0 });
        },
        .sink = std::move(sink),
    };
}

enum Axis : uint8_t {
    Grow,
    Move
};

/** One of a body's two times, and how far back it has been on it. */
struct Time {
    std::shared_ptr<Kriya::Course> course;
    double last {}, returned {};

    void put(double seconds)
    {
        course->seek(seconds);
        last = seconds;
    }

    /** Told where the course stands now, answers how far it has gone back in all. */
    double reached(double seconds)
    {
        returned += std::max(0.0, last - seconds);
        last = seconds;
        return returned;
    }
};

struct Body {
    Lineage own, was;
    double eased { 1.0 };
    bool turned_over {};
    Anatomy anatomy;
    std::array<Time, 2> times;
    glm::vec3 place {}, from {};

    float away() const { return glm::smoothstep(0.0F, 1.0F, float(eased)); }

    Lineage line() const { return Lineage::between(was, own, away()); }

    glm::vec3 standing() const { return glm::mix(from, place, away()); }

    glm::mat4 bearing() const
    {
        const float over = turned_over ? glm::pi<float>() * away() : 0.0F;
        return moved(standing()) * turned(over, { 1, 0, 0 });
    }
};

struct World {
    std::array<Body, rig.most> bodies;
    size_t count { 1 };
    size_t focus {};
    Axis axis { Grow };
    uint64_t seed { 3 };

    std::atomic<bool> back {}, held {}, turn_axis {}, copy {}, next {}, again {};
    std::atomic<float> pace { 1.0F };
};

glm::vec3 place_of(size_t index)
{
    constexpr float golden = 2.399963F, spread = 1.9F;
    const float turn = golden * index;
    const float out = spread * std::sqrt(float(index));
    return { out * std::cos(turn), 0.0F, out * std::sin(turn) };
}

void begin(World& world)
{
    world.count = 1;
    world.focus = 0;
    world.axis = Grow;
    Body& first = world.bodies.front();
    first.own = first.was = Lineage::drawn(++world.seed);
    first.eased = 1.0;
    first.turned_over = false;
    first.place = first.from = place_of(0);
    for (auto& time : first.times) {
        time.returned = 0.0;
    }
    first.times[Grow].put(story.first_age);
    first.times[Move].put(story.move_start);
}

/** A copy of the focused body at the same two times, easing into its own way of doing both. */
void sidestep(World& world)
{
    if (world.count == rig.most) {
        MF_PRINT("[times] no room for another copy\n");
        return;
    }
    const Body& source = world.bodies[world.focus];
    Body& made = world.bodies[world.count];
    made.was = source.line();
    made.own = Lineage::drawn(++world.seed);
    made.eased = 0.0;
    made.turned_over = world.count % rig.turn_over_every == rig.turn_over_every - 1;
    made.anatomy = source.anatomy;
    made.from = source.place;
    made.place = place_of(world.count);
    for (size_t axis : { Grow, Move }) {
        made.times[axis].returned = source.times[axis].returned;
        made.times[axis].put(source.times[axis].course->time());
    }
    world.focus = world.count++;
}

}

/**
 * @brief A jointed body with two separate times: how grown it is, and where it is in its movement.
 *
 * Tab changes which time runs. Hold Left to take the focused body back along that time, and it
 * does not come back the way it went. Up and Down change the pace, B copies it sideways, N walks
 * the copies, Space holds, R starts again. Right drag looks, W A S D Q E move.
 */
void compose()
{
    auto window = create_window({ "Two times", 1280, 720 });
    auto& world = *store(std::make_shared<World>());

    auto authored = author_body();
    const auto skin = std::make_shared<const Kakshya::MeshSkin>(std::move(authored.skin));
    auto shape = vega.MeshWriterNode();
    shape->set_mesh(authored.vertices, authored.indices);
    shape->compute_frame();

    auto many = vega.InstanceNetwork();
    for (size_t i = 0; i < rig.most; ++i) {
        many->add_slot("body" + std::to_string(i), shape);
        many->get_slot(i).palette.assign(rig.joints, glm::mat4(1.0F));
        many->get_slot(i).visible = false;
    }
    many->get_slot(0).skin = skin;

    auto drawn = vega.mint(StructureConfig::Instances {
        .network = many,
        .render = { .target_window = window, .fragment_shader = "body.frag.spv" },
    });
    Kinesis::NavigationConfig view;
    view.initial_eye = { 0.0F, 2.1F, 2.9F };
    view.fov_radians = 0.75F;
    view.near_plane = 0.05F;
    view.far_plane = 120.0F;
    bind_fly_preset(window, drawn->get_render_processor(), view);
    drawn->get_render_processor()->set_cull_mode(Portal::Graphics::CullMode::NONE);

    Kriya::ReflowBuilder<Anatomy> growth(nullptr, {}, 0.0, get_scheduler());
    Kriya::ReflowBuilder<Palette> movement(nullptr, {}, 0.0, get_scheduler());

    for (size_t i = 0; i < rig.most; ++i) {
        Body& body = world.bodies[i];

        growth.route(computed<Anatomy>(
            story.grown_at,
            [&body](double seconds) {
                const double returned = body.times[Grow].reached(seconds);
                return grown(body.line(), seconds / story.grown_at, returned / story.grown_at);
            },
            [&body](const auto& made, const auto&) { body.anatomy = *made; }));

        movement.route(computed<Palette>(
            2.0 * story.move_start,
            [&body, skin](double seconds) {
                const double returned = body.times[Move].reached(seconds);
                return posed(body.line(), body.anatomy, *skin, seconds, returned);
            },
            [many, i](const auto& palette, const auto&) { many->get_slot(i).palette = *palette; }));
    }

    const auto growing = store(growth.start());
    const auto moving = store(movement.start());
    for (size_t i = 0; i < rig.most; ++i) {
        world.bodies[i].times[Grow].course = growing->courses()[i];
        world.bodies[i].times[Move].course = moving->courses()[i];
    }
    begin(world);

    on_key_pressed(window, IO::Keys::Left, [&world] { world.back = true; }, "back");
    on_key_released(window, IO::Keys::Left, [&world] { world.back = false; }, "forth");
    on_key_pressed(window, IO::Keys::Tab, [&world] { world.turn_axis = true; }, "axis");
    on_key_pressed(window, IO::Keys::B, [&world] { world.copy = true; }, "sideways");
    on_key_pressed(window, IO::Keys::N, [&world] { world.next = true; }, "next");
    on_key_pressed(window, IO::Keys::Space, [&world] { world.held = !world.held; }, "hold");
    on_key_pressed(window, IO::Keys::R, [&world] { world.again = true; }, "again");
    const auto pace = [&world](float by) {
        world.pace = std::clamp(world.pace * by, reading.slowest, reading.fastest);
    };
    on_key_pressed(window, IO::Keys::Up, [pace] { pace(reading.step); }, "faster");
    on_key_pressed(window, IO::Keys::Down, [pace] { pace(1.0F / reading.step); }, "slower");

    schedule_metro(1.0 / 60.0, [&world, many] {
        if (world.again.exchange(false)) {
            begin(world);
        }
        if (world.turn_axis.exchange(false)) {
            world.axis = world.axis == Grow ? Move : Grow;
            MF_PRINT("[times] {}\n", world.axis == Grow ? "growing" : "moving");
        }
        if (world.copy.exchange(false)) {
            sidestep(world);
        }
        if (world.next.exchange(false)) {
            world.focus = (world.focus + 1) % world.count;
        }

        for (size_t i = 0; i < rig.most; ++i) {
            Body& body = world.bodies[i];
            const bool live = i < world.count;
            const bool back = i == world.focus && world.back;
            const double speed = !live || world.held ? 0.0 : (back ? reading.backward : 1.0);
            for (size_t axis : { Grow, Move }) {
                body.times[axis].course->speed(world.axis == axis ? speed * world.pace : 0.0);
            }
            body.eased = std::min(1.0, body.eased + 1.0 / (60.0 * story.parting_seconds));

            auto& slot = many->get_slot(i);
            slot.visible = live;
            slot.transform = body.bearing();
            slot.tint = glm::vec3(i == world.focus ? 1.0F : story.unfocused);
            slot.dirty = true;
        }
    }, "axes", Vruta::ProcessingToken::FRAME_ACCURATE);

    window->show();
}
