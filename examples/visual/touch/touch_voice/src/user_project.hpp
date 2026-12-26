#include "MayaFlux/MayaFlux.hpp"
#include "MayaFlux/SimulationIncludes.hpp"
#include "MayaFlux/WorkflowIncludes.hpp"
#include "MayaFlux/Yantra/Workflows/Common/Audio/AudioEditor.hpp"

void settings()
{
}

namespace {

namespace Forma = MayaFlux::Portal::Forma;
using namespace MayaFlux::Yantra;
using Material = std::shared_ptr<Common::AudioSource>;

/** The form: how finely its surface is marched and how it lies in the sound field. */
constexpr struct {
    uint32_t most = 512; ///< Grains given to the card at once
    uint32_t cells = 88; ///< Cells along each side of the marched volume
    double grain = 0.16; ///< Seconds of the voice in a grain
    double hop = 0.12; ///< Seconds from one grain's start to the next in the voice
    float width = 1.2F; ///< World reach of the sound field round the middle
    float height = 1.35F; ///< World reach of a grain's wait, up and down; form.frag holds it
    float ease = 0.14F; ///< Share of the way a grain travels each frame
    float touch = 0.14F; ///< How near the pointer's ray takes a grain
    uint32_t arranged = 3; ///< Frame the grains are laid out on
    uint32_t drawn = 8; ///< Frame the form is first given to the card
} form;

/** One measure along the voice, between 0 and 1. */
struct Track {
    std::vector<uint64_t> at;
    std::vector<float> value;

    [[nodiscard]] float operator()(uint64_t frame) const
    {
        if (value.empty()) {
            return 0.0F;
        }
        const size_t next = std::ranges::lower_bound(at, frame) - at.begin();
        if (next == 0 || next >= value.size()) {
            return value[std::min(next, value.size() - 1)];
        }
        const float into = frame - at[next - 1];
        const float between = at[next] - at[next - 1];
        return std::lerp(value[next - 1], value[next], into / between);
    }
};

/** A measure's curve, scaled between its own least and most. */
Track scaled(const Common::AudioCurves& curves)
{
    Track track { .at = curves.positions, .value = {} };
    if (curves.lines.empty() || curves.lines.front().empty()) {
        return track;
    }
    const auto [low, high] = std::ranges::minmax(curves.lines.front());
    const double span = std::max(high - low, 1.0e-12);
    for (const double v : curves.lines.front()) {
        track.value.push_back((v - low) / span);
    }
    return track;
}

/** @brief Ask Voiced for one of its measures, which it then also draws under its plots. */
Track measure(Voiced::VoicedWorkflow& voiced, const Material& source,
    std::string_view analyzer, std::string_view method)
{
    const auto same = [](std::string_view a, std::string_view b) {
        const auto letter = [](char x, char y) { return std::tolower(x) == std::tolower(y); };
        return std::ranges::equal(a, b, letter);
    };
    const auto offered = voiced.measures();
    for (size_t i = 0; i < offered.size(); ++i) {
        if (same(offered[i].first, analyzer) && same(offered[i].second, method)) {
            if (const auto curves = voiced.add_measure(source, i)) {
                return scaled(*curves);
            }
        }
    }
    MF_WARN(Journal::Component::USER, Journal::Context::Runtime,
        "No measure {} {}", analyzer, method);
    return {};
}

/** @brief The pitch Voiced heard, in octaves above 55 Hz over six, zero where unsure. */
Track heard_pitch(const Common::AudioSource& source)
{
    Track track { .at = source.pitch_at, .value = {} };
    for (size_t i = 0; i < source.pitch_hz.size(); ++i) {
        const float hz = source.pitch_hz[i];
        const bool sure = source.pitch_sure[i] >= Common::k_pitch_sure && hz > 55.0F;
        const float octaves = sure ? std::log2(hz / 55.0F) : 0.0F;
        track.value.push_back(std::min(octaves / 6.0F, 1.0F));
    }
    return track;
}

/** @brief The frame a grain begins at. */
uint64_t start_of(const Kakshya::RegionSegment& grain)
{
    const uint64_t within = grain.offset_in_region.empty() ? 0 : grain.offset_in_region.front();
    return grain.source_region.start_coordinates.front() + within;
}

/** The eye on the form. It turns slowly, and a right drag turns it by hand. */
struct Eye {
    float around { 0.6F };
    float above { 0.25F };
    glm::vec2 last {};
    bool held {};

    [[nodiscard]] Kinesis::ViewTransform view() const
    {
        const float level = std::cos(above);
        const glm::vec3 from = 3.9F
            * glm::vec3(level * std::sin(around), std::sin(above), level * std::cos(around));
        return Kinesis::look_at_perspective(from, glm::vec3(0.0F), glm::radians(42.0F),
            16.0F / 9.0F, 0.05F, 40.0F);
    }
};

/** The pitch along the voice and the selected stretch, as form.frag reads them. */
struct Tones {
    std::array<glm::vec4, 7> pitch {};
    glm::vec4 chosen { 2.0F, 2.0F, 0.0F, 0.0F };
};

/** Both editors, what is read from them, and what the card is given. */
struct Sculpture {
    std::shared_ptr<Voiced::VoicedWorkflow> voiced;
    std::shared_ptr<Granular::GrainView> grains;
    Material source;
    Track harmonicity; ///< Frays a limb where low
    Track flux; ///< Kinks a limb where the sound changes
    Track pitch; ///< Leans a limb
    std::vector<double> sound;
    std::vector<glm::vec4> table = std::vector<glm::vec4>(1 + size_t { form.most } * 4);
    std::vector<glm::vec3> where = std::vector<glm::vec3>(form.most); ///< As drawn now
    std::shared_ptr<Buffers::ComputeMeshBuffer> body;
    std::map<uint64_t, size_t> starting; ///< Which grain starts at a frame
    std::optional<size_t> pulled;
    float depth {};
    Eye eye;
    uint32_t frame {};
};

/** @brief Where the sound field puts a grain, in the world. */
glm::vec3 to_world(glm::vec3 spot)
{
    return { spot.x * form.width, spot.z * form.height, spot.y * form.width };
}

/** @brief The place of the sound field a point of the world stands for. */
glm::vec3 to_field(glm::vec3 at)
{
    const glm::vec3 spot(at.x / form.width, at.z / form.width, at.y / form.height);
    return glm::clamp(spot, glm::vec3(-1.0F), glm::vec3(1.0F));
}

/** @brief Lay the grains out to be heard: spread round four outputs, weighed by level. */
void arrange(Granular::GrainView& grains)
{
    Granular::ScatterStep spaced;
    spaced.values = { 0.03 };

    Granular::ScatterStep round;
    round.quantity = Granular::ScatterQuantity::SPREAD;
    round.field = Granular::ScatterField::PERCENTILE;
    round.map = Granular::ScatterMap::LINEAR;
    round.measures = { RegionMeasure {} };

    Granular::ScatterStep weigh;
    weigh.quantity = Granular::ScatterQuantity::WEIGHED;
    weigh.field = Granular::ScatterField::DRAWN;
    weigh.map = Granular::ScatterMap::LINEAR;
    weigh.low = 0.4;
    weigh.high = 1.7;

    grains.set_grain(form.grain, form.hop);
    grains.cut();
    grains.scatter()->outputs = 4;
    grains.scatter()->steps = { spaced, round, weigh };
    grains.as_stage(true);
}

/** @brief How loud a grain is in each quarter of it, from its own samples. */
glm::vec4 envelope(const Sculpture& art, uint64_t start)
{
    const uint64_t quarter = form.grain * art.source->rate / 4.0;
    glm::vec4 out(0.0F);
    for (int q = 0; q < 4; ++q) {
        const uint64_t from = std::min<uint64_t>(start + q * quarter, art.sound.size());
        const uint64_t to = std::min<uint64_t>(from + quarter, art.sound.size());
        double peak = 0.0;
        for (uint64_t i = from; i < to; ++i) {
            peak = std::max(peak, std::abs(art.sound[i]));
        }
        out[q] = std::sqrt(peak / art.source->peak);
    }
    return out;
}

/** @brief The row of the grain that this one is connected to, or -1. */
float joined_to(const Sculpture& art, const Kakshya::RegionSegment& grain)
{
    const auto* stretches = grain.get(connected_to());
    if (!stretches || stretches->empty()) {
        return -1.0F;
    }
    const auto other = art.starting.find(stretches->front().first);
    return other == art.starting.end() ? -1.0F : other->second;
}

/**
 * @brief Give the card what both editors hold, and march the form again if it moved.
 *
 * Each grain travels toward its place a share of the way each frame, so what an
 * edit changes is seen changing.
 */
void tabulate(Sculpture& art)
{
    const auto list = art.grains->grains();
    if (!list || list->empty()) {
        return;
    }
    const size_t count = std::min<size_t>(list->size(), form.most);
    art.starting.clear();
    for (size_t g = 0; g < count; ++g) {
        art.starting[start_of((*list)[g])] = g;
    }

    const auto chosen = art.grains->selected();
    std::vector<glm::vec4> next(art.table.size());
    next[0].x = count;
    for (size_t g = 0; g < count; ++g) {
        const auto spot = art.grains->spot(g);
        if (!spot) {
            continue;
        }
        const auto& grain = (*list)[g];
        const uint64_t start = start_of(grain);
        const glm::vec3 to = to_world(*spot);
        const bool there = glm::distance(art.where[g], to) < 0.002F;
        art.where[g] = there ? to : glm::mix(art.where[g], to, form.ease);

        const size_t at = 1 + 4 * g;
        next[at] = glm::vec4(art.where[g], std::ranges::contains(chosen, g) ? 1.0F : 0.0F);
        next[at + 1] = glm::vec4(art.pitch(start), 0.0F, art.harmonicity(start), art.flux(start));
        next[at + 2] = glm::vec4(joined_to(art, grain),
            art.source->level.at(start).value_or(1.0F), 1.0F, 0.0F);
        next[at + 3] = envelope(art, start);
    }

    if (next != art.table) {
        art.table = std::move(next);
        art.body->set_dirty();
    }
}

/** @brief Take the grain the pointer's ray passes nearest, in both editors. */
void take_grain(Sculpture& art, glm::vec2 at)
{
    const auto ray = Kinesis::ray_through(at, art.eye.view());
    const auto list = art.grains->grains();
    float nearest = form.touch;
    art.pulled.reset();

    for (size_t g = 0; list && g < std::min<size_t>(list->size(), form.most); ++g) {
        const glm::vec3 to = art.where[g] - ray.origin;
        const float along = glm::dot(to, ray.direction);
        const float away = glm::length(to - ray.direction * along);
        if (away < nearest) {
            nearest = away;
            art.depth = along;
            art.pulled = g;
        }
    }

    if (art.pulled) {
        const uint64_t start = start_of((*list)[*art.pulled]);
        const uint64_t length = form.grain * art.source->rate;
        art.grains->select({ *art.pulled });
        art.voiced->select(start, start + length);
    }
}

/** @brief Carry the taken grain under the pointer, which writes its place in the sound field. */
void pull_grain(Sculpture& art, glm::vec2 at)
{
    if (!art.pulled) {
        return;
    }
    const auto ray = Kinesis::ray_through(at, art.eye.view());
    art.grains->move(*art.pulled, to_field(ray.origin + ray.direction * art.depth), true);
}

/** @brief The window's one region: the left button takes and carries a grain, the right turns. */
void take_hands(Forma::Surface& surface, const std::shared_ptr<Sculpture>& art)
{
    const uint32_t all = surface.layer()
                             .add(Forma::Element {}.with_rect({ -1.0F, -1.0F }, { 1.0F, 1.0F }))
                             .id();

    surface.ctx().subscribe_drag(all, IO::MouseButtons::Left,
        [art](uint32_t, glm::vec2 at) { pull_grain(*art, at); },
        [art](uint32_t, glm::vec2 at) { take_grain(*art, at); },
        [art](uint32_t, glm::vec2) { art->pulled.reset(); });

    surface.ctx().subscribe_drag(all, IO::MouseButtons::Right,
        [art](uint32_t, glm::vec2 at) {
            art->eye.around -= (at.x - art->eye.last.x) * 2.5F;
            const float tilted = art->eye.above - (at.y - art->eye.last.y) * 1.5F;
            art->eye.above = glm::clamp(tilted, -1.3F, 1.3F);
            art->eye.last = at;
        },
        [art](uint32_t, glm::vec2 at) {
            art->eye.last = at;
            art->eye.held = true;
        },
        [art](uint32_t, glm::vec2) { art->eye.held = false; });
}

/** @brief Each frame: turn the eye, hand the card what the editors hold, and tint. */
void tick(Sculpture& art)
{
    if (!art.eye.held) {
        art.eye.around += 0.0022F;
    }
    if (++art.frame == form.arranged) {
        arrange(*art.grains);
    }
    if (art.frame < form.drawn) {
        return;
    }
    tabulate(art);

    Tones tones;
    const uint64_t length = art.source->length;
    const size_t rows = tones.pitch.size() * 4;
    for (size_t i = 0; i < rows; ++i) {
        tones.pitch[i / 4][i % 4] = art.pitch(length * i / rows);
    }
    if (art.source->selected) {
        const double whole = length;
        tones.chosen.x = art.source->selected->first / whole;
        tones.chosen.y = art.source->selected->second / whole;
    }
    art.body->get_render_processor()->set_push_constant_data(tones);
}

/** @brief The surface marched on the card from the table of grains, lit and tinted. */
std::shared_ptr<Buffers::ComputeMeshBuffer> march(const std::shared_ptr<Sculpture>& art,
    const std::shared_ptr<Core::Window>& window)
{
    auto body = vega.mint(StructureConfig::Isosurface {
        .config = Buffers::ComputeMeshBuffer::Config {
            .source = std::filesystem::path { "sculpt.comp.spv" },
            .bounds_min = glm::vec3(-1.6F),
            .bounds_max = glm::vec3(1.6F),
            .resolution_x = form.cells,
            .resolution_y = form.cells,
            .resolution_z = form.cells,
        },
        .render = { .target_window = window,
            .vertex_shader = "form.vert.spv",
            .fragment_shader = "form.frag.spv" },
    });

    const auto field = body->get_field_processor();
    field->add_binding("grains", { 0, 1 });
    field->feed("grains", [art] { return Kakshya::DataVariant(art->table); });

    const auto surface = body->get_render_processor();
    surface->set_push_constant_size<Tones>();
    surface->set_view_transform_source(
        [art] { return art->eye.view(); }, true, Portal::Graphics::CullMode::NONE);
    return body;
}

}

/**
 * @brief Two editors that ship with MayaFlux, and a form marched on the card from both.
 *
 * Every grain the grain editor cuts is a limb as thick as its own samples are
 * loud. It stands where the grain editor's sound field has it: the angle is the
 * speaker it plays from, the distance out its weight, the height how long it
 * waits after the grain before. Limbs near one another melt into one body, and
 * grains you connect are joined. Voiced's pitch leans each limb, what is not
 * harmonic frays it, a change in the sound kinks it, and the gain you draw
 * there swells it. Press hear in the grain editor to hear the arrangement. Left
 * drag carries a grain, right drag turns the form.
 */
void compose()
{
    auto recording = choose_audio_bounded(48000 * 45, true);
    if (!recording) {
        return;
    }

    auto art = store(std::make_shared<Sculpture>());
    art->voiced = std::make_shared<Voiced::VoicedWorkflow>(get_scheduler(), get_buffer_manager(),
        Voiced::VoicedOptions { .io = get_io_manager() });
    art->source = art->voiced->add(recording, "voice");
    art->sound = std::get<std::vector<double>>(art->voiced->samples(art->source).data.front());

    /** Voiced draws every measure asked of it. The form takes two, and its pitch. */
    const auto measured = [&art](std::string_view analyzer, std::string_view method) {
        return measure(*art->voiced, art->source, analyzer, method);
    };
    art->harmonicity = measured("waveform", "harmonicity");
    measured("spectral", "centroid");
    art->flux = measured("spectral", "flux");
    measured("waveform", "crest_factor");
    measured("waveform", "crossing_rate");
    art->pitch = heard_pitch(*art->source);
    art->voiced->set_editing(art->source, true);
    art->voiced->show();

    art->grains = std::make_shared<Granular::GrainView>(
        get_scheduler(), get_buffer_manager(), art->source,
        [voiced = art->voiced](
            std::shared_ptr<Kakshya::DynamicSoundStream> made, std::string name) {
            voiced->add(std::move(made), std::move(name));
        });

    auto window = create_window({ "Form", 1280, 720 });
    art->body = march(art, window);

    auto surface = Forma::create_surface({ .window = window, .name = "form" });
    take_hands(surface, art);
    surface.each_frame("form", [art] { tick(*art); });

    window->show();
}
