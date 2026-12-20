#include "MayaFlux/Kakshya/Source/TextureCollection.hpp"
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
    constexpr uint32_t width = 480;
    constexpr uint32_t height = 270;
    constexpr double rate = 60.0;
    constexpr double begin = 4.0;
    constexpr double phrase_length = 2.5;
    constexpr double slow_length = 1.0;
    constexpr double trail_a_behind = -0.4;
    constexpr double trail_b_behind = -0.8;
    constexpr double wander_share = 0.17;
    constexpr uint64_t crossings_per_wander = 3;
    constexpr uint32_t readers_total = 5;
    constexpr uint64_t memory_ceiling = 1ULL << 30;

    auto window = create_window({ "A film as a place", 1280, 720 });

    auto io = get_io_manager();
    auto [film, sound] = choose_video({ .target_width = width, .target_height = height });
    auto frames = io->hook_video_container_to_buffer(film);

    const double duration = film->get_duration_seconds();
    const uint64_t layer_bytes = static_cast<uint64_t>(width) * height * 4;
    const uint64_t wanted = static_cast<uint64_t>(std::ceil((duration + 1.0) * rate)) * layer_bytes;
    Kakshya::TextureCollectionSpec spec { .width = width, .height = height, .max_bytes = std::min(wanted, memory_ceiling) };
    auto whole = std::make_shared<Kakshya::TextureCollection>(spec);
    const double reach = std::min(static_cast<double>(spec.max_bytes / layer_bytes) / rate, duration);

    auto builder = create_chimera(
        { .width = width, .height = height, .ring_frames = readers_total },
        { .target_window = window, .fragment_shader = "place.frag" });

    builder.record(Kriya::BufferOperation::capture_to_collection(frames, whole));

    builder.layer().from(whole).speed(0.0).params({ 0.0F, 0.0F, 0.0F, 0.0F });
    for (uint32_t i = 1; i < readers_total; ++i) {
        builder.layer().from(whole).speed(0.0).enters_after(begin);
    }

    auto readers = std::make_shared<Readers>();
    auto clock = std::make_shared<double>(0.0);

    builder.every(1.0 / rate, [=](Kriya::Chimera& set) {
        *clock += 1.0 / rate;
        const uint64_t head = whole->get_write_head();
        const double newest = static_cast<double>(head) / rate;
        const double span = std::min(newest, reach);
        const bool whole_film = newest >= reach;

        set.params(0, glm::vec4(static_cast<float>(*clock), static_cast<float>(span * rate),
                          static_cast<float>(readers->phrase_in * rate),
                          static_cast<float>(readers->phrase ? phrase_length * rate : 0.0)));

        auto make = [](double in, double out, Kriya::CourseEdge edge, double speed) {
            return Kriya::Course::create(rate,
                Kriya::CourseSetting { .speed = speed, .in = in, .out = out, .edge = edge });
        };

        if (!readers->phrase) {
            set.cut(0, 0.0);
            if (span < begin) {
                return;
            }
            readers->phrase_in = 0.25 * span;
            readers->phrase = make(readers->phrase_in, readers->phrase_in + phrase_length, Kriya::CourseEdge::PingPong, 1.0);
            readers->slow = make(0.5 * span, 0.5 * span + slow_length, Kriya::CourseEdge::Loop, 0.5);
            readers->trail_a = make(0.0, span, Kriya::CourseEdge::Loop, 1.0);
            readers->trail_b = make(0.0, span, Kriya::CourseEdge::Loop, 1.0);
            readers->trail_a->follow(readers->phrase, trail_a_behind);
            readers->trail_b->follow(readers->phrase, trail_b_behind);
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
                set.cut(0, std::max(newest - step->time, 2.0 / rate));
            }
        } else {
            set.cut(0, 0.0);
        }

        const std::array<std::shared_ptr<Kriya::Course>, readers_total - 1> ghosts {
            readers->phrase, readers->slow, readers->trail_a, readers->trail_b
        };
        for (size_t i = 0; i < ghosts.size(); ++i) {
            const auto step = ghosts[i]->advance();
            if (step) {
                set.cut(i + 1, std::max(newest - step->time, 2.0 / rate));
            }
        }

        const uint64_t wanders = readers->phrase->crossings() / crossings_per_wander;
        if (wanders != readers->wanders) {
            readers->wanders = wanders;
            const double room = span - phrase_length;
            readers->phrase_in = std::fmod(0.25 * span + static_cast<double>(wanders) * wander_share * span, room);
            readers->phrase->range(readers->phrase_in, readers->phrase_in + phrase_length);
        }
    });

    store(builder.start());
    window->show();
}
