#include "MayaFlux/Kriya/Course.hpp"
#include "MayaFlux/MayaFlux.hpp"
#include "MayaFlux/WorkflowIncludes.hpp"

void settings()
{
}

namespace {

/** @brief How the films are kept and exchanged. */
constexpr struct {
    uint32_t width = 512;
    uint32_t height = 288;
    double frame_rate = 60.0;
    double longest = 20.0; ///< seconds of a film that are kept
    double blend_seconds = 0.35; ///< how long the two films take to change places
} reel;

/** @brief One film held whole on the graphics card, and the reader that walks through it. */
struct Film {
    std::shared_ptr<Kakshya::TextureCollection> held;
    std::shared_ptr<Kriya::Course> reader;
};

/**
 * @brief A piece of the poem.
 *
 * Where it starts in the sound that is made, where it lay in the poem, and where it lies on the path.
 */
struct Piece {
    uint64_t begins;
    double poem;
    double along;
};

/** @brief Copy a film onto the card as it plays, give the stack a layer that reads it, and make its reader. */
Film add_film(auto& builder, const auto& video, double weight)
{
    auto frames = get_associated_buffer(video | Graphics);
    const uint64_t layers = reel.longest * reel.frame_rate;
    Kakshya::TextureCollectionSpec spec {
        .width = reel.width,
        .height = reel.height,
        .max_bytes = 4ULL * reel.width * reel.height * layers,
    };
    auto held = std::make_shared<Kakshya::TextureCollection>(spec);

    builder.record(Kriya::BufferOperation::capture_to_collection(frames, held));
    builder.layer().from(held).speed(0.0).params({ 0.0F, 0.0F, 0.0F, 0.0F });

    auto reader = Kriya::Course::create(reel.frame_rate, { .in = 0.0, .out = reel.longest, .edge = Kriya::CourseEdge::Loop });
    reader->weight(weight);
    return { held, reader };
}

/** @brief The pieces of a path of grains in the order they sound, each with its two places. */
std::vector<Piece> read_path(const Yantra::Datum<Kakshya::RegionGroup>& path)
{
    const auto& grains = path.data.regions;

    uint64_t poem_end = 1;
    for (const auto& grain : grains) {
        poem_end = std::max(poem_end, grain.end_coordinates[0] + 1);
    }
    const double poem_frames = poem_end;
    const double steps = std::max(grains.size() - 1.0, 1.0);

    std::vector<Piece> pieces;
    uint64_t begins = 0;
    for (size_t i = 0; i < grains.size(); ++i) {
        const double along = 1.0 - std::abs(2.0 * i / steps - 1.0);
        pieces.push_back({ begins, grains[i].start_coordinates[0] / poem_frames, along });
        begins += grains[i].end_coordinates[0] + 1 - grains[i].start_coordinates[0];
    }
    return pieces;
}

/** @brief The poem told along its path of likeness and back, cutting both films each time a new piece begins. */
void tell_poem(const std::array<Film, 2>& films)
{
    using namespace MayaFlux::Yantra;

    const auto sound = choose_audio_bounded(30 * Config::get_sample_rate(), true);
    if (!sound) {
        return;
    }

    FeatureExtractorConfig onsets;
    onsets.method = ExtractionMethod::ONSET_PIECES;

    Granular::GrainSorterConfig alike;
    alike.method = Granular::GrainOrder::LIKENESS;
    alike.measures = {
        { .by = MeasuredBy::ENERGY, .energy = EnergyMethod::SPECTRAL },
        { .by = MeasuredBy::ENERGY, .energy = EnergyMethod::ZERO_CROSSING },
    };

    Granular::GrainSorterConfig back;
    back.method = Granular::GrainOrder::MIRROR;

    auto path = Granular::Grains(sound);
    path.cut(onsets).order(alike).order(back).joined();
    const auto pieces = read_path(path.found());

    auto& voice = make_persistent(create_tap_set_from_stream(path.to_stream()).tap().on_channels({ 0, 1 }).start());

    auto cues = vega.RelationNetwork() | Audio[0];
    cues->add<StepOperator>([&voice, films, pieces, last = pieces.size()](
                                const std::shared_ptr<StepOperator>&, std::span<RelationSlot>, uint32_t) mutable {
        const auto here = voice.position(0);
        if (!here) {
            return;
        }

        size_t now = 0;
        while (now + 1 < pieces.size() && pieces[now + 1].begins <= *here) {
            ++now;
        }
        if (now == last) {
            return;
        }
        last = now;

        films[0].reader->seek_normalized(pieces[now].poem);
        films[0].reader->fade_weight(1.0 - pieces[now].along, reel.blend_seconds);
        films[1].reader->seek_normalized(pieces[now].along);
        films[1].reader->fade_weight(pieces[now].along, reel.blend_seconds);
    });
}

}

/** @brief Two dances at once: one in windows cut by a plate, both cut by the likeness path of a poem as it is told. */
void compose()
{
    auto window = create_window({ "Two dances at once", 1280, 720 });

    const IO::VideoLoadConfig size { .target_width = reel.width, .target_height = reel.height };
    const auto dancers = choose_video(size).first;
    const auto ring = choose_video(size).first;
    if (!dancers || !ring) {
        return;
    }

    auto builder = create_chimera(
        { .width = reel.width, .height = reel.height, .ring_frames = 3 },
        { .target_window = window, .fragment_shader = "plate.frag" });

    const std::array<Film, 2> films { add_film(builder, dancers, 1.0), add_film(builder, ring, 0.0) };
    builder.layer().from("data/textures/backdrop.jpg").fit(Portal::Graphics::FitMode::COVER);

    builder.every(1.0 / reel.frame_rate, [films](auto& set) {
        for (size_t i = 0; i < films.size(); ++i) {
            const double newest = films[i].held->get_write_head() / reel.frame_rate;
            films[i].reader->range(0.0, newest);
            if (const auto step = films[i].reader->advance()) {
                set.cut(i, std::max(newest - step->time, 2.0 / reel.frame_rate));
            }
            set.level(i, films[i].reader->weight());
            set.params(i, glm::vec4(newest * reel.frame_rate, 0.0, 0.0, 0.0));
        }
    });

    tell_poem(films);
    store(builder.start());
    window->show();
}
