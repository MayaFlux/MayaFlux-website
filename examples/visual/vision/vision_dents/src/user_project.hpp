#pragma once

#include "MayaFlux/MayaFlux.hpp"
#include "MayaFlux/SimulationIncludes.hpp"
#include "MayaFlux/WorkflowIncludes.hpp"

#include "MayaFlux/Kinesis/Covariation.hpp"
#include "MayaFlux/Kinesis/TemporalMeasures.hpp"

void settings()
{
}

/*
 * A film seen through dents that two hands hold in a field.
 *
 * The left hand holds a well and the right hand a hill. A dent bends where the picture is read and pulls its colour through
 * time: a well shows the future of the film and a hill shows its past. The longer a hand stays, the heavier its dent. A flick
 * lets the dent go as rings. Rough motion roughens a dent, and a rhythm in the motion makes it breathe. The field between the
 * hands relaxes to a ramp of time. Fast and long movements throw off a few sparks, and each wrist leaves a trail. Both wrists
 * moving together set how fast the film plays, and the hands closing or parting run it forward or back.
 *
 * Where a hand is only says where its dent sits. What the dent does comes from how the hand moves: how fast, how long it stays,
 * how rough or rhythmic it is, and what the other hand is doing.
 *
 * Read the file from the top: measure a wrist, collect what both wrists tell the shaders, play the film, build the two grids,
 * and put them together in compose() at the end.
 */

// ---------------------------------------------------------------------------------------------------------------------------
// 1. Measuring a wrist
// ---------------------------------------------------------------------------------------------------------------------------

/** How many analyses of a wrist are kept, a few seconds' worth. */
constexpr size_t memory = 48;

/** @brief The size the film is read at. */
constexpr struct {
    /** The size the film is read at. */
    uint32_t width = 480;
    uint32_t height = 270;
} film_size;

/** Everything known about one wrist. Filled in by watch(). */
struct Wrist {
    Kinesis::MotionChannel<glm::vec2> channel { Kinesis::Stochastic::EstimateModel::QUIET_PERIOD_FLOOR, 8, 0.0, 6 };
    glm::vec2 place { 0.5F };
    glm::vec2 velocity { 0.0F };
    bool seen = false;
    double step = 0.1; ///< Seconds between analyses.
    float mass = 0.6F; ///< How much dent the hand holds: 0.6 while it is carried, up to 1 when it has stayed.
    float peak = 0.0F; ///< The fastest recent speed, for spotting a flick.
    float flicked = 0.0F; ///< One when a flick has just been stopped, until it is read.
    float since_flick = 1.0F;
    std::vector<double> speeds;
    std::vector<double> xs;
    std::vector<double> ys;
};

/** Takes one analysed position. A wrist that is not seen holds where it was. */
void watch(Wrist& wrist, glm::vec2 at, bool seen, double step)
{
    wrist.seen = seen;
    wrist.step = step;
    wrist.channel.update(seen ? at : wrist.place, step);
    wrist.place = {
        static_cast<float>(wrist.channel.estimate_for_component(0).value()),
        static_cast<float>(wrist.channel.estimate_for_component(1).value()),
    };
    wrist.velocity = wrist.channel.derivative<1>();
    const float speed = glm::length(wrist.velocity);

    const auto keep = [](std::vector<double>& values, double value) {
        values.push_back(value);
        if (values.size() > memory) {
            values.erase(values.begin());
        }
    };
    keep(wrist.speeds, speed);
    keep(wrist.xs, wrist.place.x);
    keep(wrist.ys, wrist.place.y);

    // Staying in one cell of the frame builds mass, one analysis at a time.
    const float stayed = static_cast<float>(wrist.channel.trajectory_2d()->dwell_count()) / 10.0F;
    wrist.mass = std::lerp(wrist.mass, std::lerp(0.6F, 1.0F, std::clamp(stayed, 0.0F, 1.0F)), 0.15F);

    // A flick is a fast stroke that the hand then brakes hard. It lets the whole dent go.
    wrist.since_flick += static_cast<float>(step);
    wrist.peak = std::max(speed, wrist.peak * 0.85F);
    if (wrist.peak > 0.8F && speed < 0.35F * wrist.peak && wrist.since_flick > 0.7F) {
        wrist.flicked = 1.0F;
        wrist.since_flick = 0.0F;
        wrist.peak = 0.0F;
        wrist.mass = 0.0F;
    }
}

float speed_of(const Wrist& wrist) { return glm::length(wrist.velocity); }
float busy(const Wrist& wrist) { return glm::smoothstep(0.25F, 1.2F, speed_of(wrist)); }
float fast(const Wrist& wrist) { return glm::smoothstep(0.7F, 1.8F, speed_of(wrist)); }
float holding(const Wrist& wrist) { return glm::smoothstep(0.7F, 1.0F, wrist.mass); }

/**
 * How rough the wrist's speed has been, the period of the repetition in its more travelled direction and how strongly it
 * repeats, each weighted by how much the wrist is moving.
 */
glm::vec4 feel(const Wrist& wrist)
{
    const double rough = wrist.speeds.size() > 3 ? Kinesis::roughness(wrist.speeds, wrist.step) : 0.0;
    const auto& along = Kinesis::excursion(wrist.xs) > Kinesis::excursion(wrist.ys) ? wrist.xs : wrist.ys;
    const auto beat = along.size() >= memory ? Kinesis::estimate_period(along, wrist.step, 0.5, 2.0) : Kinesis::PeriodEstimate {};
    return {
        std::clamp(static_cast<float>(rough) / 6.0F, 0.0F, 1.0F) * busy(wrist),
        static_cast<float>(beat.period),
        std::max(0.0F, static_cast<float>(beat.strength)) * busy(wrist),
        0.0F,
    };
}

/**
 * Whether two wrists are drawing together or parting, as the slope of the distance between them over the last second or two,
 * as a fraction of that distance per second. Negative is closing, positive is parting, and a pair held at one distance is zero.
 */
float approach(const Wrist& a, const Wrist& b, double step)
{
    const size_t count = std::min({ a.xs.size(), b.xs.size(), size_t { 16 } });
    if (count < 8) {
        return 0.0F;
    }
    std::vector<double> apart(count);
    for (size_t i = 0; i < count; ++i) {
        const size_t from_a = a.xs.size() - count + i;
        const size_t from_b = b.xs.size() - count + i;
        apart[i] = std::hypot(a.xs[from_a] - b.xs[from_b], a.ys[from_a] - b.ys[from_b]);
    }
    const std::vector<double> nothing(count, 0.0);
    const double gap = std::max(apart.back(), 0.1);
    return std::clamp(static_cast<float>(Kinesis::approach_rate(apart, nothing, step) / gap), -3.0F, 3.0F);
}

// ---------------------------------------------------------------------------------------------------------------------------
// 2. What both wrists tell the shaders
// ---------------------------------------------------------------------------------------------------------------------------

/** What the shaders read. Places are in window coordinates running down. */
struct Reading {
    glm::vec4 hand_a { 0.0F }; ///< The left wrist: place, mass of its dent, and whether it is seen.
    glm::vec4 hand_b { 0.0F }; ///< The right wrist.
    glm::vec4 kick { 0.0F }; ///< A pulse for each wrist's released dent.
    glm::vec4 feel_a { 0.0F }; ///< How rough the motion is, the period of its rhythm, and how strong that rhythm is.
    glm::vec4 feel_b { 0.0F };
    glm::vec4 fire { 0.0F }; ///< A flick, then fast motion, of each wrist, for the sparks.
    glm::vec4 hold { 0.0F }; ///< How long each wrist has held its dent.
    glm::vec4 vel { 0.0F }; ///< Each wrist's velocity.
    float approach = 0.0F; ///< Negative while the wrists close, positive while they part.
    float pace = 0.0F; ///< How much both wrists are moving together.
};

/** Both wrists, what the last analysis made of them, and the same values eased toward it every frame. */
struct Hands {
    Wrist left;
    Wrist right;
    Reading seen;
    Reading now;
    float frame = 0.0F;
};

/** Takes one result of the pose analysis. */
void read_pose(Hands& hands, Yantra::Vision::VisionMatrix& matrix)
{
    using namespace Kinesis::Vision;

    const auto& analysis = matrix.analysis();
    if (!analysis.pose) {
        return;
    }
    const auto poses = vision_poses(analysis.assembly);
    if (poses.empty()) {
        return;
    }
    const auto visible = vision_values<uint32_t>(*poses.front(), "visible");
    const double step = 1.0 / std::clamp(matrix.analysis_rate(), 2.0, 30.0);

    constexpr size_t left_wrist = 9;
    constexpr size_t right_wrist = 10;
    for (const auto& [wrist, joint] : { std::pair { &hands.left, left_wrist }, std::pair { &hands.right, right_wrist } }) {
        const auto& at = poses.front()->vertices[joint].position;
        watch(*wrist, glm::vec2(at.x, at.y), visible[joint] != 0U, step);
    }

    const auto in_window = [](const Wrist& wrist) {
        return glm::vec4(1.0F - 2.0F * wrist.place.x, 2.0F * wrist.place.y - 1.0F, wrist.mass, wrist.seen ? 1.0F : 0.0F);
    };
    Reading& seen = hands.seen;
    seen.hand_a = in_window(hands.left);
    seen.hand_b = in_window(hands.right);
    seen.kick = { std::exchange(hands.left.flicked, 0.0F), std::exchange(hands.right.flicked, 0.0F), 0.0F, 0.0F };
    seen.fire = { 0.0F, 0.0F, fast(hands.left), fast(hands.right) };
    seen.hold = { holding(hands.left), holding(hands.right), 0.0F, 0.0F };
    seen.vel = { -2.0F * hands.left.velocity.x, 2.0F * hands.left.velocity.y, -2.0F * hands.right.velocity.x, 2.0F * hands.right.velocity.y };
    seen.feel_a = feel(hands.left);
    seen.feel_b = feel(hands.right);
    seen.approach = approach(hands.left, hands.right, step) * std::max(busy(hands.left), busy(hands.right));
    seen.pace = glm::smoothstep(0.1F, 1.2F, std::sqrt(speed_of(hands.left) * speed_of(hands.right)));
}

/** A measurement that came out as NaN or infinite counts as nothing measured. */
glm::vec4 clean(glm::vec4 value)
{
    for (int i = 0; i < 4; ++i) {
        value[i] = std::isfinite(value[i]) ? value[i] : 0.0F;
    }
    return value;
}

float clean(float value) { return std::isfinite(value) ? value : 0.0F; }

/**
 * Once a frame: moves every value toward what the last analysis saw, quickly for the wrists and slowly for the pace, so that an
 * analysis a few times a second does not step the picture. A pulse is not moved toward anything: it is kept until it fades.
 */
void settle(Hands& hands)
{
    hands.frame += 1.0F;
    Reading& seen = hands.seen;
    Reading& now = hands.now;
    constexpr float follow = 0.3F;

    now.hand_a = glm::mix(clean(now.hand_a), clean(seen.hand_a), follow);
    now.hand_b = glm::mix(clean(now.hand_b), clean(seen.hand_b), follow);
    now.feel_a = glm::mix(clean(now.feel_a), clean(seen.feel_a), follow);
    now.feel_b = glm::mix(clean(now.feel_b), clean(seen.feel_b), follow);
    now.fire = glm::mix(clean(now.fire), clean(seen.fire), follow);
    now.hold = glm::mix(clean(now.hold), clean(seen.hold), follow);
    now.vel = glm::mix(clean(now.vel), clean(seen.vel), follow);
    now.approach = std::lerp(clean(now.approach), clean(seen.approach), follow);
    now.pace = std::lerp(clean(now.pace), clean(seen.pace), 0.05F);

    now.kick = glm::max(clean(seen.kick), clean(now.kick) * 0.9F);
    now.fire.x = now.kick.x;
    now.fire.y = now.kick.y;
    seen.kick = glm::vec4(0.0F);
}

/** Opens the camera, finds the wrists in it and keeps their measurements current. Nothing of the camera is drawn. */
std::shared_ptr<Hands> track_wrists(const std::shared_ptr<Core::Window>& window)
{
    static auto vision = create_vision_workflow();

    auto camera = choose_camera();
    auto matrix = Yantra::Vision::VisionMatrix::create({});
    matrix->create_operation<Yantra::PoseAnalyzer>("pose");
    matrix->create_operation<Yantra::PoseMotionAnalyzer>("motion");

    // A lattice over the frame turns a wrist's path into cells, so staying in one place can be told from passing through.
    auto hands = std::make_shared<Hands>();
    const Kinesis::Lattice2D cells { .resolution = { 6, 4 }, .bounds = { .min = glm::vec2(0.0F), .max = glm::vec2(1.0F) } };
    hands->left.channel.enable_trajectory_2d(cells, memory);
    hands->right.channel.enable_trajectory_2d(cells, memory);

    // The stream wants somewhere to record to. This piece reads the analysis and keeps no pictures.
    auto nowhere = std::make_shared<Kakshya::TextureCollection>(
        Kakshya::TextureCollectionSpec { .width = 16, .height = 9, .ring_layers = 2 });
    auto stream = vision->process_to_stream({
        .source = camera,
        .matrix = matrix,
        .layers = { .width = 16, .height = 9, .ring_frames = 2 },
        .fit = Portal::Graphics::FitMode::STRETCH,
        .record = {
            { nowhere, [hands](Yantra::Vision::VisionMatrix& result) -> std::shared_ptr<Core::VKImage> {
                 read_pose(*hands, result);
                 return nullptr;
             } },
        },
    });
    stream.render({
        .target_window = window,
        .fragment_shader = "hidden.frag",
        .draw_band = Portal::Graphics::DrawBand::BACKDROP,
    });
    stream.layer();
    static auto chimera = stream.start();

    schedule_task("dents_wrists", Kriya::each_cycle([hands] { settle(*hands); }));
    return hands;
}

// ---------------------------------------------------------------------------------------------------------------------------
// 3. The film
// ---------------------------------------------------------------------------------------------------------------------------

/**
 * Plays a film through the three frames the picture reads: the present, and one a good way behind and ahead of it.
 *
 * The film plays once in real time while its frames are copied into a collection on the graphics card. As soon as a second of it
 * is copied, a Course starts looping over what is copied so far, and the loop grows as the copying goes on. The Course's speed is
 * the pace both wrists set by moving together, and the wrists closing or parting nudge it forward or back.
 */
void start_film(const std::shared_ptr<Kakshya::VideoFileContainer>& film, const std::shared_ptr<Buffers::RenderProcessor>& renderer, const std::shared_ptr<Hands>& hands)
{
    constexpr uint32_t reach = 120; // Frames between the present frame and the past or future one.
    constexpr float slowest = 2.0F; // Frames a second with both wrists still.
    constexpr float fastest = 12.0F; // Frames a second with both wrists moving briskly.
    constexpr float scrub = 20.0F; // Frames a second added for each unit of closing or parting.

    const auto playing = get_io_manager()->hook_video_container_to_buffer(film);
    const double native = static_cast<double>(film->get_num_frames()) / film->get_duration_seconds();

    auto clip = std::make_shared<Kakshya::TextureCollection>(Kakshya::TextureCollectionSpec { .width = film_size.width, .height = film_size.height });
    auto playhead = Kriya::Course::create(
        60.0,
        { .speed = 0.0, .out = film->get_duration_seconds(), .edge = Kriya::CourseEdge::Loop },
        true);

    // The picture reads three frames: the present, the past and the future.
    const std::array<const char*, 3> samplers { "film", "film_past", "film_future" };
    for (uint32_t i = 0; i < samplers.size(); ++i) {
        renderer->add_binding(samplers[i], Buffers::ShaderBinding(0, 2 + i, vk::DescriptorType::eCombinedImageSampler));
    }
    const auto show = [renderer, clip, samplers](std::array<uint32_t, 3> frames) {
        for (size_t i = 0; i < samplers.size(); ++i) {
            renderer->bind_texture({ .name = samplers[i], .image = clip->to_image(frames[i]) });
        }
    };

    schedule_sequence({
        { 0.5, [renderer, playing, samplers] {
             for (const char* name : samplers) {
                 renderer->bind_texture({ .name = name, .image = playing->get_gpu_texture() });
             }
         } },
    }, "dents_bind", Vruta::ProcessingToken::FRAME_ACCURATE);

    struct Progress {
        uint64_t copied = 0; // The film's last frame that was copied.
        uint32_t shown = std::numeric_limits<uint32_t>::max();
        bool held = false; // Showing one early frame until there is enough to play.
        bool playing = false;
        bool done = false; // The whole film is copied.
    };
    auto progress = std::make_shared<Progress>();

    // Every frame until the film has played through: copy what it shows into the collection, and let the playhead run over it.
    schedule_task("dents_copy", Kriya::each_cycle([=] {
        if (progress->done) {
            return;
        }
        const auto& at = film->get_read_position();
        const uint64_t played = at.empty() ? 0 : at.front();
        if (played > 0 && played != progress->copied) {
            if (const auto image = playing->get_gpu_texture()) {
                clip->append(image);
                progress->copied = played;
            }
        }
        const uint64_t copied = clip->get_write_head();
        if (!progress->held && copied > 2) {
            progress->held = true;
            show({ 2, 2, 2 });
        }
        if (copied >= static_cast<uint64_t>(native)) {
            playhead->range(0.0, static_cast<double>(copied) / native);
            if (!progress->playing) {
                progress->playing = true;
                playhead->start();
            }
        }
        progress->done = film->get_num_frames() > 0 && played + 1 >= film->get_num_frames();
    }));

    // Every frame: set the playhead's speed from the wrists, move it, and show the frames around it.
    schedule_task("dents_playhead", Kriya::each_cycle([=] {
        if (!progress->playing) {
            return;
        }
        const Reading& now = hands->now;
        playhead->speed(std::lerp(slowest, fastest, now.pace) / native);
        if (std::abs(now.approach) > 0.15F) {
            playhead->nudge(-scrub * now.approach / 60.0 / native);
        }
        (void)playhead->advance();

        const auto total = static_cast<uint32_t>(clip->get_write_head());
        const auto present = std::min(static_cast<uint32_t>(playhead->time() * native), total - 1);
        if (present == progress->shown) {
            return;
        }
        progress->shown = present;
        show({ present, (present + total - reach % total) % total, (present + reach) % total });
    }));
}

// ---------------------------------------------------------------------------------------------------------------------------
// 4. The two grids
// ---------------------------------------------------------------------------------------------------------------------------

/**
 * The grid whose cells are a field of height, velocity, scar and stain that the wrists dent. Its picture is the film seen
 * through that field, drawn as one sprite per cell, big enough to overlap its neighbours on any screen.
 */
std::shared_ptr<Buffers::RelaxationGridBuffer> make_field(const std::shared_ptr<Core::Window>& window, const std::shared_ptr<Hands>& hands)
{
    auto grid = vega.evolve(
        Buffers::RelaxationGridBuffer::GridConfig {
            .width = 320,
            .height = 180,
            .rule = {
                .state = Kakshya::GpuDataFormat::VEC4_F32,
                .shader = "rule.comp.spv",
                .constants = std::vector<Buffers::RelaxationGridBuffer::GridConfig::Constant>(24, 0.0F),
            },
            .emit = {
                .state = Kakshya::GpuDataFormat::VEC4_F32,
                .shader = "emit.comp.spv",
                .constants = std::vector<Buffers::RelaxationGridBuffer::GridConfig::Constant>(4, 0.0F),
            },
        },
        {
            .target_window = window,
            .vertex_shader = "point.vert.spv",
            .fragment_shader = "point.frag.spv",
        });
    if (!grid) {
        return grid;
    }

    // What the rule shader reads. The offsets are bytes into its push constants, in the order the shader declares them.
    const auto reading = [hands](glm::vec4 Reading::*member) {
        return [hands, member] { return Kakshya::GpuValue { hands->now.*member }; };
    };
    auto rule = grid->step_processor();
    rule->feed("clock", [hands] { return Kakshya::GpuValue { glm::vec2(hands->frame / 60.0F, hands->frame) }; }, 8);
    rule->feed("hand_a", reading(&Reading::hand_a), 16);
    rule->feed("hand_b", reading(&Reading::hand_b), 32);
    rule->feed("kick", reading(&Reading::kick), 48);
    rule->feed("feel_a", reading(&Reading::feel_a), 64);
    rule->feed("feel_b", reading(&Reading::feel_b), 80);
    return grid;
}

/**
 * The grid whose cells are marks that follow the wrists: a trail, a few sparks from flicks and fast or long movements, and in
 * the last two cells the wrists themselves as rings. It is drawn over the picture.
 */
std::shared_ptr<Buffers::RelaxationGridBuffer> make_marks(const std::shared_ptr<Core::Window>& window, const std::shared_ptr<Hands>& hands)
{
    auto grid = vega.evolve(
        Buffers::RelaxationGridBuffer::GridConfig {
            .width = 64,
            .height = 32,
            .rule = {
                .state = Kakshya::GpuDataFormat::MAT4_F32,
                .shader = "marks_rule.comp.spv",
                .constants = std::vector<Buffers::RelaxationGridBuffer::GridConfig::Constant>(24, 0.0F),
            },
            .emit = {
                .state = Kakshya::GpuDataFormat::MAT4_F32,
                .shader = "marks_emit.comp.spv",
                .constants = std::vector<Buffers::RelaxationGridBuffer::GridConfig::Constant>(12, 0.0F),
            },
        },
        {
            .target_window = window,
            .vertex_shader = "point.vert.spv",
            .fragment_shader = "marks_point.frag.spv",
            .draw_priority = 3,
        });
    if (!grid) {
        return grid;
    }

    const auto reading = [hands](glm::vec4 Reading::*member) {
        return [hands, member] { return Kakshya::GpuValue { hands->now.*member }; };
    };
    auto rule = grid->step_processor();
    rule->feed("clock", [hands] { return Kakshya::GpuValue { glm::vec2(hands->frame / 60.0F, hands->frame) }; }, 8);
    rule->feed("hand_a", reading(&Reading::hand_a), 16);
    rule->feed("hand_b", reading(&Reading::hand_b), 32);
    rule->feed("fire", reading(&Reading::fire), 48);
    rule->feed("hold", reading(&Reading::hold), 64);
    rule->feed("vel", reading(&Reading::vel), 80);

    auto emit = grid->emit_processor();
    emit->feed("ring_a", reading(&Reading::hand_a), 16);
    emit->feed("ring_b", reading(&Reading::hand_b), 32);
    return grid;
}

// ---------------------------------------------------------------------------------------------------------------------------
// 5. Putting it together
// ---------------------------------------------------------------------------------------------------------------------------

void compose()
{
    auto window = create_window({ .title = "Dents", .width = 1280, .height = 720 });

    const auto hands = track_wrists(window);
    const auto field = make_field(window, hands);
    const auto marks = make_marks(window, hands);
    if (!field || !marks) {
        return;
    }

    auto [film, sound] = choose_video({ .target_width = film_size.width, .target_height = film_size.height });
    if (!film) {
        return;
    }
    start_film(film, field->get_render_processor(), hands);
    window->show();
}
