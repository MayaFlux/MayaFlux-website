#pragma once

#include "MayaFlux/MayaFlux.hpp"

#include "MayaFlux/Kinesis/Differential.hpp"

#include "voice.hpp"

void settings()
{
}

namespace {

/**
 * The one grammar. Only the last letter grows, drawn by weight among a step, a leap, a turn and an
 * answer to whatever was heard. A full word changes one letter a generation in place of growing.
 */
void teach(RewriteOperator& word)
{
    using Env = RewriteOperator::Environment;
    using Emit = RewriteOperator::EmitSymbol;

    const auto next = [&word](int step, double turn, double weight, bool answering) {
        word.replace({
            .predecessor = 'S',
            .predicate = [answering](const Symbol&, const Env& env) {
                return env.position + 1 == env.word.size() && env.word.size() < limb.longest
                    && (!answering || !env.inputs.empty());
            },
            .weight = weight,
            .successor = [step, turn, answering](const Symbol& s, const Env& env,
                const Emit& emit) {
                Symbol born = s;
                const int sung = s.parameters[Degree];
                const int rungs = degrees;
                born.parameters[Degree]
                    = answering ? env.inputs.front() : (sung + step + rungs) % rungs;
                born.parameters[Bend] = std::clamp(s.parameters[Bend] * turn + 0.03 * step,
                    -0.45, 0.45);
                born.parameters[Length] = step > 1 ? 1.35 : (step < 0 ? 0.75 : 1.0);
                born.parameters[Duration] = step == 0 ? 0.5 : 0.22;
                emit(s);
                emit(born);
            },
        });
    };
    next(1, 1.0, 0.35, false);
    next(-1, -1.0, 0.25, false);
    next(3, 0.6, 0.15, false);
    next(0, -0.7, 0.1, false);
    next(2, 1.2, 0.6, true);

    word.replace({
        .predecessor = 'S',
        .predicate = [](const Symbol&, const Env& env) {
            if (env.word.size() != limb.longest || env.inputs.empty()) {
                return false;
            }
            const size_t heard = env.inputs.back();
            return env.position == heard % limb.longest;
        },
        .successor = [](const Symbol& s, const Env& env, const Emit& emit) {
            Symbol changed = s;
            changed.parameters[Degree] = env.inputs.front();
            changed.parameters[Bend] = -s.parameters[Bend];
            emit(changed);
        },
    });
}

/** The matrix that takes the scene into what a renderer's camera sees. */
glm::mat4 seen_by(const RenderProcessor& renderer)
{
    if (const auto& cell = renderer.get_view_cell()) {
        return cell->read().first;
    }
    const auto& source = renderer.get_view_transform_source();
    return source ? source().view : glm::mat4(1.0F);
}

/** The pose a word takes: letter k drives arm k % 5, segment k / 5; the one that sounds swells. */
Palette posed(const Body& body, std::span<const Symbol> phrase,
    const Kakshya::MeshSkin& skin, double moment)
{
    constexpr float sway = 0.22F, twist = 0.14F, swell = 0.9F, stub = 0.35F;
    constexpr float reaching = 0.3F, coiling = 0.16F, recoiling = 0.45F, shorter = 0.35F,
        shudder = 1.2F;
    constexpr float cupping = 0.11F;
    constexpr double beat = 0.45, lag = 0.055, root_turn = 0.12;

    Palette palette(limb.joints, glm::mat4(1.0F));
    const float facing = moment * root_turn;
    const glm::mat4 root = turned(facing, { 0, 1, 0 });
    palette[0] = root * skin.inverse_bind[0];
    const size_t voiced = body.voiced;

    const float bearing = std::atan2(-body.toward.z, body.toward.x);
    const float drawn = std::max(body.bond, 0.0F);
    const float repelled = std::max(-body.bond, 0.0F);

    for (size_t a = 0; a < limb.arms; ++a) {
        glm::mat4 family = root * heading(a);
        const float arm_at = glm::two_pi<float>() * a / limb.arms + facing;
        const float off = Kinesis::angular_delta(bearing, arm_at);
        const float facing_it = std::pow(std::max(std::cos(off), 0.0F), 2.0F);
        for (size_t s = 0; s < limb.segments; ++s) {
            const size_t k = s * limb.arms + a;
            const size_t j = joint_of(a, s);
            const bool written = k < phrase.size();
            const float born = !written ? 0.0F : (k + 1 == phrase.size() ? body.unfolding : 1.0F);
            const auto& letter = phrase[written ? k : 0].parameters;
            const double travel = glm::two_pi<double>() * (moment * beat - lag * k);
            const float wind = coiling * drawn * std::sin(travel * 2.0) * facing_it;
            const float lean = facing_it * off * (drawn * reaching - repelled * reaching * 0.5F);
            const float pitch = letter[Bend] * (1.0F - drawn * facing_it)
                + sway * std::sin(travel) + recoiling * repelled * facing_it + wind
                + cupping * body.rally * (1.0F + facing_it);
            const float yaw = twist * std::cos(travel * 0.5) + (s < 3 ? lean : wind);
            const float length = s == 0 ? 0.0F
                                        : limb.segment * letter[Length] * born
                    * (1.0F + shorter * facing_it * (drawn - repelled));
            const bool sounds = written && k == voiced && body.open;
            const float thick = born * (1.0F + (sounds ? swell : 0.0F) + shudder * body.jolt);

            family = family * moved({ length, 0, 0 })
                * turned(yaw, { 0, 1, 0 }) * turned(pitch, { 0, 0, 1 });
            palette[j] = family * sized({ born, thick * (stub + (1.0F - stub)), thick })
                * skin.inverse_bind[j];
        }
    }
    return palette;
}

/**
 * How far a word has been written for an age,
 * rewritten from its first letter when time goes back.
 */
void write(Body& body, double age)
{
    constexpr double seconds_a_letter = 0.35;
    const uint64_t wanted = std::max(age, 0.0) / seconds_a_letter;
    body.unfolding = std::fmod(std::max(age, 0.0), seconds_a_letter) / seconds_a_letter;

    if (wanted < body.written && body.word->restore_axiom()) {
        body.written = 0;
    }
    if (wanted > body.written) {
        std::vector<double> inputs = body.heard;
        while (body.written < wanted) {
            if (!inputs.empty()) {
                inputs.back() = body.written;
            }
            if (body.word->rewrite(1, inputs) != RewriteOperator::RewriteResult::REWRITTEN) {
                break;
            }
            ++body.written;
        }
    }
    (void)body.word->submit();
}

/** The bodies as drawn: one skinned mesh placed once for each, and the buffer that shows them. */
struct Shoal {
    std::shared_ptr<InstanceNetwork> many;
    std::shared_ptr<InstanceNetworkBuffer> drawn;
    std::shared_ptr<const Kakshya::MeshSkin> skin;
};

Shoal make_shoal(const std::shared_ptr<Core::Window>& window)
{
    auto authored = author_body();
    auto shape = vega.MeshWriterNode();
    shape->set_mesh(authored.vertices, authored.indices);
    shape->compute_frame();

    Shoal shoal {
        .many = vega.InstanceNetwork(),
        .drawn = {},
        .skin = std::make_shared<const Kakshya::MeshSkin>(std::move(authored.skin)),
    };
    for (size_t i = 0; i < limb.most; ++i) {
        shoal.many->add_slot("body" + std::to_string(i), shape);
        shoal.many->get_slot(i).palette.assign(limb.joints, glm::mat4(1.0F));
        shoal.many->get_slot(i).visible = false;
    }
    shoal.many->get_slot(0).skin = shoal.skin;
    shoal.drawn = vega.mint(StructureConfig::Instances {
        .network = shoal.many,
        .render = { .target_window = window, .fragment_shader = "body.frag.spv" },
    });
    return shoal;
}

/** The middle one's flesh, drawn at whatever size keeps it in its room. */
std::shared_ptr<MeshBuffer> make_heart(const std::shared_ptr<Core::Window>& window, Family& family)
{
    auto heart = vega.MeshBuffer(Kakshya::MeshData::empty()) | Graphics;
    heart->setup_rendering({ .target_window = window, .fragment_shader = "organism.frag.spv" });
    heart->get_render_processor()->set_geometry_transform_source(
        [&family] { return sized(glm::vec3(family.centre.fit)); });
    family.centre.life = std::make_shared<Life>();
    return heart;
}

/** Gives each body where it starts, its word and its voice. */
void found(Family& family, RelationNetwork& relations)
{
    constexpr float golden = 2.399963F, spread = 2.4F;
    for (size_t i = 0; i < limb.most; ++i) {
        Body& body = family.bodies[i];
        const float turn = golden * i;
        const float out = spread * std::sqrt(i);
        body.place = out * glm::vec3(std::cos(turn), 0.0F, std::sin(turn));

        relations.add_slot({ .name = "body" + std::to_string(i) });
        const double opening = i * 3 % degrees;
        body.word = relations.add<RewriteOperator>(RewriteOperator::Config {
            .axiom = { Symbol { 'S', opening, 1.0, 0.12, 0.3 } },
            .max_word_length = limb.longest,
            .max_generations = 100000,
        });
        body.word->generator().seed(41 + i);
        body.voice = voices[i];
        teach(*body.word);
        give_voice(body, i, i > 0 ? family.bodies[(i - 1) / 2].ring : nullptr);
    }
}

/** A course whose every frame is computed for wherever it stands, and handed to a sink. */
template <typename Read, typename Sink>
auto computed(double out, Read read, Sink sink)
{
    using Frame = std::invoke_result_t<Read, double>;
    return Kriya::CourseRoute<Frame> {
        .course = { .speed = 0.0, .in = 0.0, .out = out, .edge = Kriya::CourseEdge::Hold },
        .selector = [read](const Kriya::FrameContext& context, auto& into) {
            into.push_back({ .frame = std::make_shared<const Frame>(read(context.course->time())),
                .weight = 1.0 });
        },
        .sink = sink,
    };
}

/** Reads each body's age into its word and its moment into its pose, each on its own course. */
void drive(Family& family, const Shoal& shoal)
{
    Kriya::ReflowBuilder<double> ages(nullptr, {}, 0.0, get_scheduler());
    Kriya::ReflowBuilder<Palette> poses(nullptr, {}, 0.0, get_scheduler());
    for (size_t i = 0; i < limb.most; ++i) {
        Body& body = family.bodies[i];
        ages.route(computed(
            600.0, [](double age) { return age; },
            [&body](const auto& age, const auto&) {
                if (body.live) {
                    write(body, *age);
                }
            }));
        poses.route(computed(
            2000.0,
            [&body, skin = shoal.skin](double moment) {
                const auto word = body.word->draft_word();
                return posed(body, word->symbols, *skin, moment);
            },
            [many = shoal.many, i](const auto& palette, const auto&) {
                many->get_slot(i).palette = *palette;
            }));
    }

    const auto ageing = store(ages.start());
    const auto posing = store(poses.start());
    for (size_t i = 0; i < limb.most; ++i) {
        family.bodies[i].age = ageing->courses()[i];
        family.bodies[i].moment = posing->courses()[i];
    }
}

/**
 * The middle one's past as a reflow, so it can be taken back through it
 * and shows what it gave up.
 */
void remember(Family& family, const std::shared_ptr<MeshBuffer>& heart)
{
    const auto ghost = Kriya::FrameOperation<Kakshya::MeshData>::transform(
        [&family, made = std::shared_ptr<const Kakshya::MeshData> {},
            of = std::shared_ptr<const Kakshya::MeshData> {}](
            const Kriya::FrameContext&, std::shared_ptr<const Kakshya::MeshData> past) mutable {
            const Centre& centre = family.centre;
            if (!centre.departed) {
                of.reset();
                return past;
            }
            if (of != past) {
                of = past;
                const double given_up = centre.left_from - centre.course->time();
                made = haunted(*past, *centre.departed, depth_of(given_up));
            }
            return made;
        });
    const auto recalled = store(
        Kriya::MeshReflowBuilder::sampling(
            family.centre.life, Kriya::mesh_sink(heart), 0.0, get_scheduler())
            .course({ .in = 0.0, .out = 1.0, .edge = Kriya::CourseEdge::Hold })
            .operation(ghost)
            .start());
    family.centre.course = recalled->courses().front();
    family.centre.course->speed(0.0);
}

/** What one body does each commit: makes for its seat when called, or keeps out of the way. */
void move_body(Family& family, Body& body, size_t i)
{
    constexpr float fade = 0.16F, gather_in = 0.006F, dip = 0.3F;
    constexpr float close_ring = 1.6F, seat_ring = 3.0F, wait_ring = 4.8F;
    constexpr float seat = glm::two_pi<float>() / limb.most;

    body.loudness = Kinesis::damp_asymmetric(
        body.loudness, body.open ? 1.0F : 0.0F, 0.0F, fade, frame_time);
    body.silenced = body.live && body.yields && !body.visiting;
    body.yields = false;
    body.nearest = 0.0F;

    if (!body.called) {
        body.wanted = 0.0F;
        if (body.live && family.centre.here() && glm::length(body.place) < wait_ring) {
            body.place += glm::normalize(body.place + glm::vec3(1e-3F, 0.0F, 0.0F)) * gather_in;
        }
        return;
    }

    const float angle = seat * i;
    const glm::vec3 side(std::cos(angle), 0.0F, std::sin(angle));
    const float ring = body.going ? close_ring : seat_ring - dip * body.loudness;
    body.place += (side * ring - body.place) * gather_in;
    body.toward = -side;
    body.wanted = 1.0F;
    body.heard = { note_of(family.centre.tissue->fate_toward(side)), 0.0 };
}

/** What one neighbour does to a body, by how near it is and whether their notes agree. */
void meet(Family& family, Body& body, size_t i, uint32_t id, float weight)
{
    constexpr float pull = 0.006F, closest = 2.3F, apart_at_most = 3.4F;
    for (size_t j = 0; j < limb.most; ++j) {
        Body& other = family.bodies[j];
        if (j == i || !body.live || !other.live || other.agent->id() != id) {
            continue;
        }
        const bool kin = consonant(body.degree, other.degree);
        body.yields = body.yields || (!kin && j < i && other.open);

        const glm::vec3 apart = other.place - body.place;
        const float far = glm::length(apart);
        if (body.called || weight <= body.nearest || far <= 0.0F) {
            continue;
        }
        body.nearest = weight;
        body.toward = apart / far;
        body.wanted = kin ? 1.0F : -1.0F;
        body.heard = { other.degree.load(), 0.0 };
        body.place += body.toward * (far > (kin ? closest : apart_at_most) ? pull : -pull);
    }
}

/** Makes each body a Presence that follows its slot. */
void gather(Family& family, Nexus::StateOrchestrator& orchestrator, const Shoal& shoal)
{
    constexpr float reach = 6.0F;
    for (size_t i = 0; i < limb.most; ++i) {
        Body& body = family.bodies[i];
        const uint32_t slot = i;
        body.agent = orchestrator.agent_from<Nexus::Presence>(shoal.drawn, slot, reach,
            Nexus::Agent::PerceptionFn {},
            [&family, &body, i](const Nexus::InfluenceContext&) { move_body(family, body, i); },
            [&family, &body, i](uint32_t id, float weight) { meet(family, body, i, id, weight); });
    }
}

/** The called body with an entity id, or nullptr. */
Body* called_with(Family& family, uint32_t id)
{
    const auto found = std::ranges::find_if(family.bodies, [id](const Body& body) {
        return body.live && body.called && body.agent->id() == id;
    });
    return found == family.bodies.end() ? nullptr : &*found;
}

/** Marks the circle the family gathers in and the reach of contact inside; returns the circle. */
std::shared_ptr<Nexus::Expanse> mark_middle(Family& family, Nexus::Tapestry& tapestry,
    Nexus::Fabric& fabric)
{
    const auto circle = tapestry.create_expanse(
        "circle", [](const glm::vec3& p) { return glm::length(p) < 3.5F; });
    const auto touching = [&family](bool visiting) {
        return [&family, visiting](uint32_t id) {
            if (Body* body = called_with(family, id)) {
                body->visiting = visiting;
            }
        };
    };
    const auto contact = tapestry.create_expanse(
        "contact", [](const glm::vec3& p) { return glm::length(p) < 2.1F; },
        touching(true), touching(false));
    fabric.add_expanse(circle);
    fabric.add_expanse(contact);
    return circle;
}

/** Two bodies met: each hears the other's note, and a full word takes it in. */
void embrace(Family& family, Body& mine, uint32_t id)
{
    for (Body& other : family.bodies) {
        if (&other == &mine || !other.live || !mine.live || other.agent->id() != id) {
            continue;
        }
        other.heard = { mine.degree.load(), 0.0 };
        other.jolt = mine.jolt = 1.0F;
        if (other.written >= limb.longest) {
            (void)other.word->rewrite(1, other.heard);
            (void)other.word->submit();
        }
    }
}

/** Gives every body and the middle one a hull that follows what is drawn. */
void mark_bodies(Family& family, Nexus::Tapestry& tapestry, Nexus::Fabric& fabric,
    const Shoal& shoal, const std::shared_ptr<MeshBuffer>& heart)
{
    for (size_t i = 0; i < limb.most; ++i) {
        const uint32_t slot = i;
        Body& body = family.bodies[i];
        body.hull = tapestry.create_expanse<Nexus::Hull>("hull" + std::to_string(i), shoal.drawn,
            [&family, &body](uint32_t id) { embrace(family, body, id); },
            Nexus::Expanse::CrossingFn {}, slot);
        fabric.add_expanse(body.hull);
    }
    family.centre.hull = tapestry.create_expanse<Nexus::Hull>("heart", heart,
        [&family](uint32_t id) {
            for (Body& body : family.bodies) {
                if (body.live && body.agent->id() == id) {
                    body.jolt = 1.0F;
                }
            }
        },
        Nexus::Expanse::CrossingFn {});
    fabric.add_expanse(family.centre.hull);
}

/** Calls in the waiting body nearest the middle. */
void call_nearest(Family& family, const Nexus::Fabric& fabric)
{
    if (!family.centre.here()) {
        return;
    }
    for (const auto& found : fabric.k_nearest(glm::vec3(0.0F), limb.most)) {
        for (Body& body : family.bodies) {
            if (body.live && !body.called && body.agent->id() == found.id) {
                body.called = true;
                return;
            }
        }
    }
}

/** Once all are seated, sends one in for a while to play as the rest grow. */
void send_in(Family& family, const Nexus::Expanse& circle, uint32_t fabric_id, size_t& last)
{
    constexpr double stays = 6.0;
    if (family.outing.is_pending()) {
        return;
    }
    const auto* inside = circle.occupants(fabric_id);
    std::vector<size_t> around;
    for (size_t i = 0; i < limb.most; ++i) {
        const Body& body = family.bodies[i];
        if (!body.live) {
            continue;
        }
        if (!body.called || !inside || !inside->contains(body.agent->id())) {
            return;
        }
        around.push_back(i);
    }
    if (!family.centre.here() || around.empty()) {
        return;
    }
    size_t at = family.chance.index(around.size());
    if (around[at] == last) {
        at = (at + 1) % around.size();
    }
    last = around[at];

    Body& chosen = family.bodies[last];
    family.outing.execute(
        [&chosen] {
            chosen.going = true;
            chosen.tempo.moving = true;
        },
        [&chosen] {
            chosen.going = false;
            chosen.tempo.moving = false;
        },
        stays);
    MF_PRINT("[family] body {} goes in\n", last + 1);
}

/** Reads the hulls' geometry again. */
void refit(Family& family)
{
    if (family.centre.here()) {
        family.centre.hull->refit();
    }
    for (Body& body : family.bodies) {
        if (body.live) {
            body.hull->refit();
        }
    }
}

/** Wires the calling, the visiting and the hulls' refit to their own intervals. */
void pace(Family& family, const std::shared_ptr<Nexus::Fabric>& fabric,
    const std::shared_ptr<Nexus::Expanse>& circle)
{
    constexpr double calls = 6.0, visits = 9.0, refits = 0.5;
    const auto every = [&fabric](double seconds, Nexus::Emitter::InfluenceFn fn) {
        fabric->wire(std::make_shared<Nexus::Emitter>(std::move(fn)))
            .every(seconds, Vruta::ProcessingToken::FRAME_ACCURATE)
            .finalise();
    };
    every(calls,
        [&family, fabric](const Nexus::InfluenceContext&) { call_nearest(family, *fabric); });
    every(visits,
        [&family, fabric, circle, last = size_t { limb.most }](const Nexus::InfluenceContext&) mutable {
            send_in(family, *circle, fabric->id(), last);
        });
    every(refits, [&family](const Nexus::InfluenceContext&) { refit(family); });
}

/** What a key does, to the focused one or to the family. */
void press(Family& family, int key)
{
    Tempo& own = family.tempo(family.focus);
    switch (key) {
    case std::to_underlying(IO::Keys::Left):
        family.back = true;
        break;
    case std::to_underlying(IO::Keys::Up):
        own.pace = std::min(own.pace * 1.6F, 4.0F);
        break;
    case std::to_underlying(IO::Keys::Down):
        own.pace = std::max(own.pace / 1.6F, 0.25F);
        break;
    case std::to_underlying(IO::Keys::Space):
        own.held = !own.held;
        break;
    case std::to_underlying(IO::Keys::Tab):
        own.moving = !own.moving;
        break;
    case std::to_underlying(IO::Keys::B):
        family.birth = true;
        break;
    case std::to_underlying(IO::Keys::N):
        family.next = true;
        break;
    default:
        break;
    }
}

void bind_keys(Family& family, Nexus::Fabric& fabric, const std::shared_ptr<Core::Window>& window)
{
    const auto keys = [&family](const Nexus::InfluenceContext& ctx) {
        if (const auto* key = ctx.input
            ? std::get_if<Core::WindowEvent::KeyData>(&ctx.input->data) : nullptr) {
            press(family, key->key);
        }
    };
    fabric.wire(std::make_shared<Nexus::Emitter>(keys))
        .on(window, IO::Keys::Left, true, [&family] { family.back = false; })
        .on(window, IO::Keys::Up)
        .on(window, IO::Keys::Down)
        .on(window, IO::Keys::Space)
        .on(window, IO::Keys::Tab)
        .on(window, IO::Keys::B)
        .on(window, IO::Keys::N)
        .finalise();
}

/** Moves the focus on: through the family, then the middle one. */
void walk(Family& family, size_t born)
{
    if (!family.next.exchange(false)) {
        return;
    }
    const bool past_family = family.focus != limb.most && family.focus + 1 >= born;
    family.focus = family.focus == limb.most ? 0
        : (past_family ? (family.centre.here() ? limb.most : 0) : family.focus + 1);
}

/** A child, born beside its parent at the parent's moment. The parent plays while it grows. */
void bear(Family& family, size_t born)
{
    constexpr double settle = 2.5;
    if (!family.birth.exchange(false) || born >= limb.most || family.nursing.is_pending()) {
        return;
    }
    family.nursing.execute([] {}, [] {}, settle);

    Body& child = family.bodies[born];
    Body& parent = family.bodies[(born - 1) / 2];
    parent.tempo.moving = true;
    child.heard = { parent.degree.load(), 0.0 };
    const glm::vec3 beside(std::cos(2.4F * born), 0.0F, std::sin(2.4F * born));
    child.place = parent.place + beside * 2.4F;
    child.moment->seek(parent.moment->time());
    child.cue = parent.voiced.load();
    child.live = true;
    MF_PRINT("[family] body {} born of {}\n", born + 1, (born - 1) / 2 + 1);
}

/** Runs one body's two courses at its own time. */
void run_courses(Body& body, bool back)
{
    constexpr double backward = -1.5, murmur = 0.35;
    const bool still = !body.live || body.tempo.held;
    const double speed = still ? 0.0 : (back ? backward : 1.0) * body.tempo.pace;
    body.age->speed(body.tempo.moving ? 0.0 : speed);
    const double reading = (body.tempo.moving ? speed : speed * murmur) * body.voice.pace;
    body.moment->speed(reading);
    body.rate = reading;
}

/** Where a body stands and how it leans. */
glm::mat4 stance_of(Body& body)
{
    constexpr float lean_in = 0.55F, lean_more = 0.4F;
    body.come = Kinesis::damp(body.come, body.going ? 1.0F : 0.0F, 0.55F, frame_time);
    if (!body.live || !body.called) {
        return moved(body.place);
    }
    body.rally = Kinesis::damp(body.rally, 1.0F, 1.66F, frame_time);
    const glm::vec3 about = glm::normalize(glm::cross(glm::vec3(0.0F, 1.0F, 0.0F), body.toward));
    return moved(body.place) * turned(lean_in * body.rally + lean_more * body.come, about);
}

/** Draws every body as it now is, and returns what those around the middle one sing at it. */
std::vector<Tissue::Song> pose_bodies(Family& family, InstanceNetwork& many, const glm::mat4& look)
{
    constexpr float unfocused = 0.6F, lit = 0.5F;
    std::vector<Tissue::Song> songs;
    for (size_t i = 0; i < limb.most; ++i) {
        Body& body = family.bodies[i];
        run_courses(body, i == family.focus && family.back);
        body.bond = Kinesis::damp(body.bond, body.wanted, 0.55F, frame_time);
        body.jolt = Kinesis::damp(body.jolt, 0.0F, 0.27F, frame_time);
        pan(body, look);

        auto& slot = many.get_slot(i);
        slot.visible = body.live;
        slot.transform = stance_of(body);
        slot.tint = glm::vec3((i == family.focus ? 1.0F : unfocused) + lit * body.loudness);
        slot.dirty = true;
        if (body.live && body.called) {
            songs.push_back({ .from = -body.toward,
                .loud = body.visiting ? 1.5F + body.loudness : 0.2F * body.loudness });
        }
    }
    return songs;
}

/** Lets the middle one grow toward what it hears, or go back, and keeps it in its room. */
void tend_middle(Family& family, std::vector<Tissue::Song> songs, uint64_t ticks)
{
    constexpr float room = 0.75F;
    if (!family.centre.here()) {
        return;
    }
    Centre& centre = family.centre;
    const bool back = family.focus == limb.most && family.back && !family.middle.moving;
    const float radius = centre.tissue->radius();
    centre.tissue->hear(std::move(songs));
    centre.run(back, !family.middle.moving && !family.middle.held, ticks % 2 == 0);
    if (!back) {
        const float holds = room / std::max(radius, 0.1F);
        const float ease = centre.fit < 0.8F * holds ? 3.5F : 0.55F;
        centre.fit = std::min(holds, Kinesis::damp(centre.fit, holds, ease, frame_time));
    }
}

/** One frame of the family: arrivals, births, drawing and the middle one. */
void step_family(
    Family& family, InstanceNetwork& many, const RenderProcessor& renderer, uint64_t ticks)
{
    constexpr size_t gathers = 3;

    const size_t born = std::ranges::count_if(
        family.bodies, [](const Body& body) { return body.live.load(); });
    if (!family.centre.here() && born >= gathers) {
        family.centre.arrive();
        MF_PRINT("[family] the centre arrives\n");
    }
    walk(family, born);
    bear(family, born);
    tend_middle(family, pose_bodies(family, many, seen_by(renderer)), ticks);
}

}

/**
 * @brief Bodies that are sentences: one grammar writes them, their movement reads them aloud, and
 * what each hears from the others is what it writes next.
 *
 * It starts alone. B calls a child, five at most, and the third brings the one in the middle. Each
 * keeps its own time: N walks the family and the one in the middle, and Tab (growth or movement),
 * Up and Down (pace), Space (hold) and a held Left (back) act on the focused one. Whoever goes to
 * the middle plays while the others grow. Right drag looks, W A S D Q E move.
 */
void compose()
{
    auto window = create_window({ "A family of sentences", 1920, 1080 });
    auto& family = make_persistent<Family>();

    const auto shoal = make_shoal(window);
    const auto heart = make_heart(window, family);
    Kinesis::NavigationConfig view;
    view.initial_eye = { 0.0F, 6.4F, 8.4F };
    view.fov_radians = 0.75F;
    view.near_plane = 0.05F;
    view.far_plane = 120.0F;
    bind_fly_preset(window, view);
    shoal.drawn->get_render_processor()->set_cull_mode(Portal::Graphics::CullMode::NONE);
    heart->get_render_processor()->set_cull_mode(Portal::Graphics::CullMode::NONE);

    auto relations = vega.RelationNetwork() | Audio[0];
    found(family, *relations);
    const double rate = Config::get_sample_rate();
    relations->add<StepOperator>([&family, rate, blocks = 0](const auto&,
                                     std::span<RelationSlot> slots, uint32_t frames) mutable {
        if (blocks < 3 && ++blocks == 3) {
            place_voices(family);
        }
        for (size_t i = 0; i < limb.most; ++i) {
            sing(family.bodies[i], slots[i], frames / rate);
        }
    });

    remember(family, heart);
    drive(family, shoal);

    const auto tapestry = store(create_tapestry());
    const auto orchestrator = create_orchestrator(tapestry);
    gather(family, *orchestrator, shoal);
    const auto fabric = orchestrator->fabric();
    const auto circle = mark_middle(family, *tapestry, *fabric);
    mark_bodies(family, *tapestry, *fabric, shoal, heart);
    pace(family, fabric, circle);
    bind_keys(family, *fabric, window);
    tapestry->commit_every();

    family.bodies.front().live = true;

    fabric->wire(std::make_shared<Nexus::Emitter>(
                     [&family, many = shoal.many, renderer = shoal.drawn->get_render_processor(),
                         ticks = uint64_t {}](const Nexus::InfluenceContext&) mutable {
                         step_family(family, *many, *renderer, ++ticks);
                     }))
        .every(frame_time, Vruta::ProcessingToken::FRAME_ACCURATE)
        .finalise();

    window->show();
}
