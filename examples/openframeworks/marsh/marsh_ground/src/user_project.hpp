#include "MayaFlux/MayaFlux.hpp"

#include "MayaFlux/Kinesis/Discrete/Analysis.hpp"
#include "MayaFlux/Kinesis/Discrete/Resample.hpp"

using MayaFlux::Nodes::Network::DuctNetwork;
using MayaFlux::Nodes::Network::RelationNetwork;
using MayaFlux::Nodes::Network::RelationSlot;
using MayaFlux::Nodes::Network::StepOperator;

/** @brief The numbers worth changing first. */
constexpr struct {
    float centre = 146.0F; ///< The note everything is written around, in hertz
    double blown = 2600.0; ///< The breath that would press a reed shut
    double rumble = 1.75; ///< How loud the ground is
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
const Phrase sigh { { 0.0F, 2.7F, 0.3F } };

Phrase slower(Phrase p, float by)
{
    for (auto& note : p) {
        note.seconds *= by;
        note.push *= 0.9F;
    }
    return p;
}

/** @brief A breath taken: a note that nobody blows. */
Phrase rest(float seconds) { return { { 0.0F, seconds, 0.0F } }; }

/** @brief All of it, one phrase after another. When it ends it begins again. */
const Phrase written = [] {
    Phrase all;
    for (const Phrase& p : { rest(1.6F), slower(theme, 1.25F), rest(1.3F), call, rest(1.15F),
             slower(sigh, 1.3F) }) {
        all.insert(all.end(), p.begin(), p.end());
    }
    return all;
}();

/** @brief A crooked pipe: a bulge, a dent, and a reed that cannot settle on one note. */
struct Bore {
    double length {}, base {}, flare {}, bulge {}, where {}, wide {}, dent {}, there {}, mouth {};
    double closing {}, opening {}, resonance {}, damping {}, area {}, reed {}, even {};

    double radius(double x) const
    {
        const double u = x / length, out = (u - where) / wide, in = (u - there) / 0.05;
        const double bent = bulge * std::exp(-out * out) - dent * std::exp(-in * in);
        return std::clamp(base + flare * x + bent, 0.0016, 0.06);
    }

    std::shared_ptr<DuctNetwork> build(double smoothing, double loud) const
    {
        const auto shape = [bore = *this](double x) { return bore.radius(x); };
        std::shared_ptr<DuctNetwork> pipe = vega.DuctNetwork(length, shape);
        if (mouth > 0.0 && !pipe->set_mouth_volume(mouth)) {
            MF_PRINT("This pipe keeps its plain mouth");
        }
        pipe->set({ .scale = loud, .pressure = 0.0, .smoothing = smoothing,
            .resonance = resonance, .reed_damping = damping, .noise = 0.004,
            .reed_area = area, .closing_pressure = closing,
            .opening = opening, .width = reed });
        return pipe;
    }
};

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

/** @brief The ground: two long crooked pipes, two octaves down, and what they set ringing. */
struct Rumble {
    std::array<Bore, 2> bore { {
        { 3.413, 0.0113, 0.00386, 0.03263, 0.217, 0.129, 0.0, 0.351, 3.641e-6,
          5565.0, 0.001062, 1099.0, 477.2, 0.0009812, 0.03, 0.0343 },
        { 1.158, 0.01155, 0.0, 0.01978, 0.585, 0.065, 0.0, 0.712, 3.865e-6,
          2727.0, 0.0004994, 182.7, 171.8, 0.0005276, 0.0264, 0.4788 }
    } };
    std::array<std::shared_ptr<DuctNetwork>, 2> pipe { bore[0].build(0.6, bore[0].even),
        bore[1].build(0.6, bore[1].even) };

    /** @brief A place where it rings, and where in its swing it is. */
    struct Mode {
        std::complex<double> turn, at;
        double takes;
    };
    std::vector<Mode> modes;
    std::array<Kinesis::Discrete::Resampler, 2> up { { { 12000, 48000 }, { 12000, 48000 } } };
    std::array<std::vector<double>, 2> made;
    std::array<double, 2> soft {};
    double seconds = 0.0, level = 0.0, heat = 0.0;

    Rumble()
    {
        // No place is a multiple of another. Each is a pair, almost in tune.
        const std::array hz { 27.6, 34.3, 43.9, 56.2, 73.5, 98.9, 131.8, 187.4 };
        for (int i = 0; i < 8; ++i) {
            for (const double apart : { 0.0, 0.17 + 0.05 * i }) {
                const double stays = std::exp2(-10.0 / (48000.0 * (6.5 - 0.5 * i)));
                const double turn = glm::two_pi<double>() * (hz[i] + apart) / 48000.0;
                modes.push_back({ std::polar(stays, turn), 0.0, 0.0016 / (1.0 + 0.16 * i * i) });
            }
        }
    }

    double round(double every, double from) const
    {
        return std::sin(glm::two_pi<double>() * seconds / every + from);
    }

    /** @brief Breathe through one pipe. It runs four times slower than it is heard. */
    std::vector<double> breathe(int i, size_t samples)
    {
        const double breath = 0.5 + 0.5 * (i ? round(19.0, 2.0) : round(27.0, -1.2));
        pipe[i]->set({ .pressure = bore[i].closing * (0.47 + (0.22 + 0.24 * heat) * breath),
            .resonance = bore[i].resonance * (1.0 + 0.22 * round(i ? 11.0 : 7.3, 0.0)),
            .lip = 0.15 + 0.15 * round(13.0, i) });
        while (made[i].size() < samples) {
            pipe[i]->process_batch(samples / 4);
            const auto more = up[i].push(*pipe[i]->get_audio_buffer());
            made[i].insert(made[i].end(), more.begin(), more.end());
        }
        const std::vector<double> out(made[i].begin(), made[i].begin() + samples);
        made[i].erase(made[i].begin(), made[i].begin() + samples);
        return out;
    }

    /** @brief Add it to both ears. What the horns have just played rings in it as well. */
    void pass(std::array<std::vector<double>, 2>& ears, std::vector<double>& echo, double warm)
    {
        const size_t samples = echo.size();
        seconds += samples / 48000.0;
        heat = Kinesis::damp(heat, warm, 0.53, samples / 48000.0);
        const std::array x { breathe(0, samples), breathe(1, samples) };

        // Which of the places is in front goes round slowly.
        std::array<double, 8> front;
        for (int i = 0; i < 8; ++i) {
            const double turn = 0.5 + 0.5 * round(9.0 + 2.3 * i, 1.9 * i);
            front[i] = 0.25 + 0.75 * turn * turn;
        }
        const double open = 0.045 + 0.045 * heat, loud = marsh.rumble * (0.55 + 0.45 * heat);
        for (size_t n = 0; n < samples; ++n) {
            level += 0.00004 * (loud - level);
            for (int i = 0; i < 2; ++i) {
                soft[i] += open * (x[i][n] - soft[i]);
            }
            const double in = soft[0] + soft[1] + 0.5 * echo[n];
            std::array<double, 2> rings {};
            for (int i = 0; i < 16; i += 2) {
                // A pair hands its strength to and fro.
                auto &a = modes[i], &b = modes[i + 1];
                const auto one = a.turn * a.at, two = b.turn * b.at;
                a.at = one + 0.000035 * two + a.takes * in;
                b.at = two - 0.000035 * one + b.takes * in;
                rings[0] += front[i / 2] * a.at.real();
                rings[1] += front[i / 2] * b.at.real();
            }
            for (int e = 0; e < 2; ++e) {
                ears[e][n] += level * (0.55 * soft[e] + 0.25 * soft[1 - e] + rings[e]);
            }
            echo[n] += 0.04 * level * (soft[0] + soft[1]);
        }
    }
};

/** @brief The players, and the air and the ground they are heard through. */
struct Band {
    /** @brief It comes first, so that every pipe has its breath before it plays. */
    std::shared_ptr<RelationNetwork> lungs = vega.RelationNetwork() | Audio[0];

    Horn horn;
    Echo echo;
    Rumble rumble;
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
        rumble.pass(after, send, 0.0);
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
    auto window = create_window({ .title = "Wet ground", .width = 2560, .height = 1440 });
    window->show();

    auto& band = make_persistent<Band>();

    // The horns sound by themselves. Once a block they are given their breath.
    band.lungs->add<StepOperator>(
        [&band](const std::shared_ptr<StepOperator>&, std::span<RelationSlot>, uint32_t frames) {
            band.breathe(frames / 48000.0F);
        });

    // The air over the water and the ground under it, for each ear.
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

    const auto view = Kinesis::look_at_perspective({ 0.1F, 0.24F, 0.85F }, { 0.05F, 0.0F, -0.1F },
        glm::radians(30.0F), aspect_ratio(window), 0.05F, 80.0F);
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

    show(vega.mint(StructureConfig::Object {
        .mesh = Kinesis::generate_grid(glm::vec3(0.0F), 80.0F, 80.0F, 2, 2),
        .render = { .target_window = window,
            .vertex_shader = "ground.vert.spv",
            .fragment_shader = "ground.frag.spv" },
    }));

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
