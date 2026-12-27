#include "MayaFlux/Kriya/Course.hpp"
#include "MayaFlux/MayaFlux.hpp"

void settings()
{
}

namespace {

struct Readers {
    std::shared_ptr<Kriya::Course> ground;
    std::shared_ptr<Kriya::Course> phrase;
    std::shared_ptr<Kriya::Course> slow;
    std::shared_ptr<Kriya::Course> trail_a;
    std::shared_ptr<Kriya::Course> trail_b;
    double phrase_in {};
    uint64_t wanders {};
};

}

/** @brief A film copied whole onto the graphics card, read by five independent courses and drawn where the readers disagree. */
void compose()
{
    /** @brief The film as it is kept. */
    constexpr struct {
        uint32_t width = 480;
        uint32_t height = 270;
        double rate = 60.0;
        uint64_t memory_ceiling = 1ULL << 30;
    } copy;

    /** @brief The readers and the courses they take. */
    constexpr struct {
        double begin = 4.0;
        double phrase_length = 2.5;
        double slow_length = 1.0;
        double trail_a_behind = -0.4;
        double trail_b_behind = -0.8;
        double wander_share = 0.17;
        uint64_t crossings_per_wander = 3;
        uint32_t readers_total = 5;
    } walk;

    auto window = create_window({ "A film as a place", 1280, 720 });

    auto [film, sound] = choose_video({ .target_width = copy.width, .target_height = copy.height });
    auto frames = get_associated_buffer(film | Graphics);

    const double duration = film->get_duration_seconds();
    const uint64_t layer_bytes = 4ULL * copy.width * copy.height;
    const uint64_t layers = std::ceil((duration + 1.0) * copy.rate);
    Kakshya::TextureCollectionSpec spec {
        .width = copy.width,
        .height = copy.height,
        .max_bytes = std::min(layers * layer_bytes, copy.memory_ceiling),
    };
    auto whole = std::make_shared<Kakshya::TextureCollection>(spec);
    const double layers_held = spec.max_bytes / layer_bytes;
    const double reach = std::min(layers_held / copy.rate, duration);

    auto builder = create_chimera(
        { .width = copy.width, .height = copy.height, .ring_frames = walk.readers_total },
        { .target_window = window, .fragment_shader = "place.frag" });

    builder.record(Kriya::BufferOperation::capture_to_collection(frames, whole));

    builder.layer().from(whole).speed(0.0).params({ 0.0F, 0.0F, 0.0F, 0.0F });
    for (uint32_t i = 1; i < walk.readers_total; ++i) {
        builder.layer().from(whole).speed(0.0).enters_after(walk.begin);
    }

    auto readers = std::make_shared<Readers>();
    auto clock = std::make_shared<double>(0.0);

    builder.every(1.0 / copy.rate, [=](auto& set) {
        *clock += 1.0 / copy.rate;
        const uint64_t head = whole->get_write_head();
        const double newest = head / copy.rate;
        const double span = std::min(newest, reach);
        const bool whole_film = newest >= reach;

        const double phrase_range = readers->phrase ? walk.phrase_length * copy.rate : 0.0;
        set.params(0, glm::vec4(*clock, span * copy.rate, readers->phrase_in * copy.rate, phrase_range));

        auto make = [=](double in, double out, Kriya::CourseEdge edge, double speed) {
            return Kriya::Course::create(copy.rate,
                Kriya::CourseSetting { .speed = speed, .in = in, .out = out, .edge = edge });
        };

        if (!readers->phrase) {
            set.cut(0, 0.0);
            if (span < walk.begin) {
                return;
            }
            readers->phrase_in = 0.25 * span;
            readers->phrase = make(readers->phrase_in, readers->phrase_in + walk.phrase_length, Kriya::CourseEdge::PingPong, 1.0);
            readers->slow = make(0.5 * span, 0.5 * span + walk.slow_length, Kriya::CourseEdge::Loop, 0.5);
            readers->trail_a = make(0.0, span, Kriya::CourseEdge::Loop, 1.0);
            readers->trail_b = make(0.0, span, Kriya::CourseEdge::Loop, 1.0);
            readers->trail_a->follow(readers->phrase, walk.trail_a_behind);
            readers->trail_b->follow(readers->phrase, walk.trail_b_behind);
            return;
        }

        if (whole_film && !readers->ground) {
            readers->ground = make(0.0, span, Kriya::CourseEdge::Loop, 1.0);
        }
        readers->trail_a->range(0.0, span);
        readers->trail_b->range(0.0, span);

        if (readers->ground) {
            const auto step = readers->ground->advance();
            if (step) {
                set.cut(0, std::max(newest - step->time, 2.0 / copy.rate));
            }
        } else {
            set.cut(0, 0.0);
        }

        const std::array<std::shared_ptr<Kriya::Course>, walk.readers_total - 1> ghosts {
            readers->phrase, readers->slow, readers->trail_a, readers->trail_b
        };
        for (size_t i = 0; i < ghosts.size(); ++i) {
            const auto step = ghosts[i]->advance();
            if (step) {
                set.cut(i + 1, std::max(newest - step->time, 2.0 / copy.rate));
            }
        }

        const uint64_t wanders = readers->phrase->crossings() / walk.crossings_per_wander;
        if (wanders != readers->wanders) {
            readers->wanders = wanders;
            const double room = span - walk.phrase_length;
            readers->phrase_in = std::fmod(0.25 * span + wanders * walk.wander_share * span, room);
            readers->phrase->range(readers->phrase_in, readers->phrase_in + walk.phrase_length);
        }
    });

    store(builder.start());
    window->show();
}
