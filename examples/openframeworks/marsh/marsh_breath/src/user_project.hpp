#include "MayaFlux/MayaFlux.hpp"

#include "MayaFlux/Kinesis/Discrete/Analysis.hpp"

using MayaFlux::Nodes::Network::DuctNetwork;
using MayaFlux::Nodes::Network::RelationNetwork;
using MayaFlux::Nodes::Network::RelationSlot;
using MayaFlux::Nodes::Network::StepOperator;

/** @brief The numbers worth changing first. */
constexpr struct {
    float centre = 146.0F; ///< The note everything is written around, in hertz
    double blown = 2600.0; ///< The breath that would press a reed shut
} marsh;

void settings()
{
    Config::get_global_stream_info().buffer_size = 256; // a breath can turn this often
}

enum How { Tongued, Tied, Bend };

/** @brief A note: semitones above the centre, seconds, how hard, and what the lips do. */
struct Note {
    float high = 0.0F, seconds = 0.0F, push = 0.5F;
    How how = Tongued;
};
using Phrase = std::vector<Note>;

std::vector<double> lengths_of(const Phrase& p)
{
    const auto lengths = p | std::views::transform(&Note::seconds);
    return { lengths.begin(), lengths.end() };
}

/** @brief Two leaps up, a step back, and a long look at where it arrived. */
const Phrase theme { { 0.0F, 0.62F, 0.45F }, { 3.2F, 0.21F, 0.5F, Tied },
    { 10.1F, 0.24F, 0.62F, Tied }, { 8.0F, 0.95F, 0.6F, Bend },
    { 5.1F, 0.2F, 0.5F }, { 6.9F, 0.2F, 0.55F, Tied },
    { 12.2F, 0.3F, 0.7F, Tied }, { 1.0F, 1.55F, 0.5F, Bend } };
const Phrase call { { -2.0F, 0.16F, 0.4F }, { 0.0F, 2.1F, 0.62F, Bend } };

Phrase part(const Phrase& p, size_t from, size_t to)
{
    return { p.begin() + from, p.begin() + to };
}

Phrase higher(Phrase p, float by)
{
    for (auto& note : p) {
        note.high += by;
    }
    return p;
}

/** @brief A breath taken: a note that nobody blows. */
Phrase rest(float seconds) { return { { 0.0F, seconds, 0.0F } }; }

/** @brief All of it, one phrase after another. When it ends it begins again. */
const Phrase written = [] {
    Phrase all;
    for (const Phrase& p : { rest(0.8F), part(theme, 0, 4), rest(0.9F), part(theme, 4, 8),
             rest(1.15F), call, rest(0.95F), higher(theme, 3.2F) }) {
        all.insert(all.end(), p.begin(), p.end());
    }
    return all;
}();

/** @brief A horn. Two pipes take turns, so one can be fingered while the other sounds. */
struct Horn {
    std::array<std::shared_ptr<DuctNetwork>, 2> pipe;
    Note note { 0.0F, 1.0F, 0.0F };
    std::atomic<size_t> at { 0 }; ///< Notes begun
    size_t ready = 0;
    std::atomic<float> since { 0.0F };
    float loud = 0.0F;
    std::array<float, 12> air {}; ///< How hard it swings, all along the pipe
    double wave = 0.0;

    Horn()
    {
        const std::vector widening { 0.0072, 0.0078, 0.012, 0.022 };
        for (auto& p : pipe) {
            p = vega.DuctNetwork(0.98, widening) | Audio[{ 0, 1 }];
            p->set({ .scale = 0.316, .pressure = 0.0, .noise = 0.002,
                .noise_cutoff = 1500.0, .reed_area = 1.46e-4,
                .closing_pressure = marsh.blown });
        }
    }

    /** @brief The length a pitch needs, which is a little less than half its wave. */
    static double length(double hz) { return 137.886 / hz - 0.03976 - 402.0 / (hz * hz); }

    void finger(size_t next)
    {
        const float high = written[next % written.size()].high;
        const double hz = std::clamp(marsh.centre * std::exp2(high / 12.0F), 132.0F, 686.0F);
        ready = pipe[next % 2]->set_length(length(hz)) ? next : ready;
    }

    /** @brief Once a frame: finger the next note, when the pipe that rests has died away. */
    void prepare()
    {
        const size_t next = at;
        if (next != ready && since > 0.03F) {
            finger(next);
        }
    }

    void begin(const Note& next)
    {
        note = next;
        since = 0.0F;
        at = at + 1;
    }

    /** @brief A few milliseconds of breath and lips. */
    void blow(float dt)
    {
        using Kinesis::map_clamped;
        since = since + dt;
        const float t = since, u = std::min(1.0F, t / note.seconds);
        const bool holds = note.seconds > 0.5F;

        // Breath swells into a long note and leaves before it ends. A short one is only touched.
        const float life = holds ? std::sin(glm::pi<float>() * std::pow(u, 0.62F)) : 0.85F;
        float full = 0.29F * note.push * (0.45F + 0.55F * life);
        wave += glm::two_pi<double>() * (4.6 + 0.9 * note.push) * dt;
        const float late = map_clamped(t, 0.28F, 0.78F, 0.0F, 1.0F);
        const float shake = late * (0.012F + 0.022F * note.push) * std::sin(wave);
        float lip = 0.12F, quick = holds ? 0.045F : 0.009F;
        if (note.how == Bend) {
            lip = map_clamped(t, 0.0F, 0.45F, 0.55F, 0.0F);
        }
        if (note.how == Tied) {
            quick = 0.022F;
        }
        const float push = 0.37F + full, rough = 0.0F;
        float hiss = 0.002F + (holds ? 0.007F * u * u : 0.0F) + 0.006F * rough;

        for (size_t i = 0; i < 2; ++i) {
            const bool on = note.push > 0.0F && i == (at + 1) % 2;
            pipe[i]->set({ .pressure = on ? marsh.blown * push * (1.0F + shake) : 0.0,
                .smoothing = on ? quick : 0.03F,
                .resonance = 2300.0 + 500.0 * lip,
                .reed_damping = 9000.0 - 4600.0 * rough,
                .noise = hiss,
                .lip = std::clamp(lip + 2.5F * shake, 0.0F, 1.0F) });
        }
    }

    /** @brief The pipe that sounds now. */
    const DuctNetwork& speaks() const
    {
        return *pipe[(at + 1) % 2];
    }

    /** @brief What the skin and the light need to know, from the last block that was played. */
    void listen(float dt)
    {
        const auto heard = speaks().get_audio_buffer().value_or(std::vector<double> { 0.0 });
        const auto level = Kinesis::Discrete::rms(heard, 1, heard.size(), heard.size());
        loud = std::min(1.0, 1.6 * level[0]);

        const size_t points = speaks().get_node_count();
        for (size_t i = 0; i < air.size(); ++i) {
            const auto here = speaks().get_node_output(i * (points - 1) / (air.size() - 1));
            const float swing = std::abs(here.value_or(0.0)) / marsh.blown;
            air[i] = Kinesis::damp(air[i], swing, 0.042F, dt);
        }
    }
};

/** @brief Open air over water: eight long, dark echoes that feed each other. */
struct Echo {
    std::array<std::vector<double>, 8> line;
    std::array<size_t, 8> at {};
    std::array<double, 8> soft {};

    Echo()
    {
        const std::array long_as { 1931, 2467, 3089, 3673, 4339, 5021, 5779, 6547 };
        for (size_t i = 0; i < 8; ++i) {
            line[i].resize(long_as[i]);
        }
    }

    std::array<double, 2> pass(double in)
    {
        double sum = 0.0;
        for (size_t i = 0; i < 8; ++i) {
            soft[i] += 0.23 * (line[i][at[i]] - soft[i]);
            sum += soft[i];
        }
        for (size_t i = 0; i < 8; ++i) {
            const double stays = std::exp2(-10.0 * line[i].size() / (2.3 * 48000.0));
            line[i][at[i]] = in + stays * (soft[i] - 0.25 * sum);
            at[i] = (at[i] + 1) % line[i].size();
        }
        return { 0.35 * (soft[0] - soft[2] + soft[4] - soft[6]),
            0.35 * (soft[1] - soft[3] + soft[5] - soft[7]) };
    }
};

/** @brief The players, and the air and the ground they are heard through. */
struct Band {
    /** @brief It comes first, so that every pipe has its breath before it plays. */
    std::shared_ptr<RelationNetwork> lungs = vega.RelationNetwork() | Audio[0];

    Horn horn;
    Echo echo;
    std::array<std::vector<double>, 2> after; ///< What the place adds to the horns, for each ear

    /** @brief Once a block: every horn breathes, for the block to come. */
    void breathe(float dt)
    {
        horn.blow(dt);
    }

    /** @brief What the place gives back of the block just played. */
    void answer(size_t samples)
    {
        std::vector<double> send(samples);
        const auto add = [&](const auto& pipe) {
            const auto played = pipe->get_audio_buffer().value_or(send);
            for (size_t n = 0; n < std::min(samples, played.size()); ++n) {
                send[n] += 0.08 * played[n];
            }
        };
        std::ranges::for_each(horn.pipe, add);
        after.fill(std::vector<double>(samples));
        for (size_t n = 0; n < samples; ++n) {
            const auto far = echo.pass(send[n]);
            for (int e = 0; e < 2; ++e) {
                after[e][n] = 2.0 * after[e][n] + 2.4 * far[e];
            }
        }
    }
};

/** @brief What the shaders are told, once a frame. Their side of it is in marsh.glsl. */
struct Told {
    std::vector<glm::vec4> place, bodies;
    std::vector<float> air;
    std::vector<glm::vec4> bores { 6, glm::vec4(0.0F) }; ///< No pipe is crooked yet

    void tell(const Horn& horn, float dt)
    {
        const float seconds = place.empty() ? 0.0F : place[1].y + dt;
        place = { glm::vec4(0.0F), { 0.0F, seconds, 0.0F, 1.0F } };
        bodies = { { 0.0F, 0.0F, horn.loud, 0.35F }, { 0.0F, 0.0F, 0.0F, 0.5F } };
        air.assign(horn.air.begin(), horn.air.end());
    }
};

void compose()
{
    auto window = create_window({ .title = "One breath", .width = 2560, .height = 1440 });
    window->show();

    auto& band = make_persistent<Band>();

    // The horns sound by themselves. Once a block they are given their breath.
    band.lungs->add<StepOperator>(
        [&band](const std::shared_ptr<StepOperator>&, std::span<RelationSlot>, uint32_t frames) {
            band.breathe(frames / 48000.0F);
        });

    // The air over the water, for each ear.
    auto left = vega.AudioBuffer() | Audio[0];
    attach_quick_process([&band](const std::shared_ptr<Buffers::AudioBuffer>& buffer) {
        band.answer(buffer->get_num_samples());
        buffer->get_data() = band.after[0];
    }, left);

    auto right = vega.AudioBuffer() | Audio[1];
    attach_quick_process([&band](const std::shared_ptr<Buffers::AudioBuffer>& buffer) {
        buffer->get_data() = band.after[1];
    }, right);

    // What is written, played round and round.
    schedule_pattern(Kriya::recurring(written),
        [&band](const Note& n) { band.horn.begin(n); }, lengths_of(written), "written");

    auto& tells = make_persistent<Told>();
    tells.tell(band.horn, 0.0F);
    schedule_metro(1.0 / 60.0, [&band, &tells] {
        band.horn.prepare();
        band.horn.listen(1.0F / 60.0F);
        tells.tell(band.horn, 1.0F / 60.0F);
    }, "fingers", Vruta::ProcessingToken::FRAME_ACCURATE);

    const auto view = Kinesis::look_at_perspective({ 0.0F, 0.17F, 0.42F }, { 0.0F, 0.075F, 0.0F },
        glm::radians(36.0F), aspect_ratio(window), 0.05F, 80.0F);
    const auto show = [&tells, view](const auto& drawn) {
        const auto renderer = drawn->get_render_processor();
        renderer->set_view_transform(view);
        renderer->set_cull_mode(Portal::Graphics::CullMode::NONE); // the view sets it too, so last
        const auto feed = [&](const std::string& name, uint32_t at, const auto& from) {
            renderer->add_binding(name, { 1, at });
            renderer->feed(name, [&from] { return Kakshya::DataVariant(from); });
        };
        feed("place", 0, tells.place);
        feed("bodies", 1, tells.bodies);
        feed("air", 2, tells.air);
        feed("bores", 3, tells.bores);
    };

    // One round body. The shader makes it breathe.
    const auto round = [](float t) {
        return glm::vec2(std::sin(glm::pi<float>() * t), std::cos(glm::pi<float>() * t));
    };
    auto singers = vega.mint(StructureConfig::Instances {
        .prototype_mesh = Kinesis::generate_revolution(round, 160, 192),
        .transforms = { glm::mat4(1.0F) },
        .render = { .target_window = window,
            .vertex_shader = "body.vert.spv",
            .fragment_shader = "body.frag.spv" },
    });
    singers->get_network()->get_slot(0).dirty = true; // send it again, now that it draws
    show(singers);
}
