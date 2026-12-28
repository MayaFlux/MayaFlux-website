#include "MayaFlux/MayaFlux.hpp"

using MayaFlux::Nodes::Network::DuctNetwork;

void settings()
{
}

/** @brief The numbers worth changing first. */
constexpr struct {
    float centre = 146.0F; ///< The note everything is written around, in hertz
    double blown = 2600.0; ///< The breath that would press a reed shut
} marsh;

enum How { Tongued, Tied, Bend };

/** @brief A note: semitones above the centre, seconds, how hard, and what the lips do. */
struct Note {
    float high, seconds, push = 0.5F;
    How how = Tongued;
};
using Phrase = std::vector<Note>;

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

/** @brief What is played: how long after the one before, what, and how far from the centre. */
struct Entry {
    float after;
    Phrase what;
    float moved = 0.0F;
};

const std::vector<Entry> written {
    { 0.8F, part(theme, 0, 4) }, { 2.9F, part(theme, 4, 8) },
    { 3.4F, call }, { 3.2F, theme, 3.2F },
};

/** @brief A horn. Two pipes take turns, so one can be fingered while the other sounds. */
struct Horn {
    /** @brief How wide it is, the length a pitch needs, how loud it is alone, its lowest and
     *  highest notes. */
    struct Make {
        double wide, less, wave, bend, even;
        float low, high;
    } make;
    std::array<std::shared_ptr<DuctNetwork>, 2> pipe;

    // The picture's clock hands over a line, and fingers each next note on the pipe that rests.
    Phrase line;
    float centre = 0.0F;
    size_t ready = 0;
    std::atomic<bool> plays { false };

    // The sound's clock goes along the line.
    std::atomic<size_t> at { 0 };
    std::atomic<float> since { 0.0F }, loud { 0.0F };
    std::array<std::atomic<float>, 12> air {}; ///< How hard it swings, all along the pipe
    Note note {};
    float left = 0.0F;
    double wave = 0.0;

    double length(double hz) const { return make.wave / hz - make.less - make.bend / (hz * hz); }

    Horn(const Make& made)
        : make(made)
    {
        const double w = 0.001 * make.wide;
        const std::vector<double> widening { 7.2 * w, 7.8 * w, 12.0 * w, 22.0 * w };
        for (auto& p : pipe) {
            p = vega.DuctNetwork(length(make.low), widening);
            p->set({ .scale = 1.0, .pressure = 0.0, .noise = 0.002, .noise_cutoff = 1500.0,
                .reed_area = 1.46e-4, .closing_pressure = marsh.blown });
        }
    }

    void finger(size_t next)
    {
        const double hz = centre * std::exp2(line[next].high / 12.0F);
        const double fits = std::clamp<double>(hz, make.low, make.high);
        ready = pipe[next % 2]->set_length(length(fits)) ? next : ready;
    }

    /** @brief Take a phrase, moved by octaves to where this horn can play it. */
    void take(const Phrase& phrase, float hz)
    {
        const auto [low, high] = std::ranges::minmax(phrase, {}, &Note::high);
        const auto down = std::exp2(low.high / 12.0F), up = std::exp2(high.high / 12.0F);
        while (hz * down < 0.97F * make.low && 2.0F * hz * up < 1.25F * make.high) {
            hz *= 2.0F;
        }
        while (hz * up > make.high && 0.5F * hz * down > make.low) {
            hz *= 0.5F;
        }
        line = phrase;
        centre = hz;
        at = 0;
        finger(0);
        plays = true;
    }

    /** @brief Once a frame: finger the next note, when the pipe that rests has died away. */
    void prepare()
    {
        const size_t next = at;
        if (plays && next < line.size() && next != ready && since > 0.03F) {
            finger(next);
        }
    }

    /** @brief A few milliseconds of breath and lips. */
    void blow(float dt)
    {
        left -= dt;
        since = since + dt;
        if (plays && left <= 0.0F) {
            if (at < line.size()) {
                note = line[at];
                left = note.seconds;
                since = 0.0F;
                at = at + 1;
            } else {
                plays = false;
            }
        }

        const float t = since, u = std::min(1.0F, t / std::max(note.seconds, 0.01F));
        const bool holds = note.seconds > 0.5F;

        // Breath swells into a long note and leaves before it ends. A short one is only touched.
        const float life = holds ? std::sin(glm::pi<float>() * std::pow(u, 0.62F)) : 0.85F;
        float much = 0.29F * note.push * (0.45F + 0.55F * life);
        wave += glm::two_pi<double>() * (4.6 + 0.9 * note.push) * dt;
        const float late = std::clamp((t - 0.28F) / 0.5F, 0.0F, 1.0F);
        const float shake = late * (0.012F + 0.022F * note.push) * std::sin(wave);
        float lip = 0.12F, quick = holds ? 0.045F : 0.009F;
        if (note.how == Bend) {
            lip = 0.55F * (1.0F - std::min(1.0F, t / 0.45F));
        }
        if (note.how == Tied) {
            quick = 0.022F;
        }
        const float push = 0.37F + much, rough = 0.0F;
        float hiss = 0.002F + (holds ? 0.007F * u * u : 0.0F) + 0.006F * rough;

        for (size_t i = 0; i < 2; ++i) {
            const bool on = plays && i == (at - 1) % 2;
            pipe[i]->set({ .pressure = on ? marsh.blown * push * (1.0F + shake) : 0.0,
                .smoothing = on ? quick : 0.03F,
                .resonance = 2300.0 + 500.0 * lip,
                .reed_damping = 9000.0 - 4600.0 * rough,
                .noise = hiss,
                .lip = std::clamp(lip + 2.5F * shake, 0.0F, 1.0F) });
        }
    }

    /** @brief The next samples, and what the skin and the light need to know about them. */
    std::vector<double> sound(size_t samples)
    {
        blow(samples / 48000.0F);
        std::vector<double> out(samples);
        const auto add = [&](const auto& p, double much) {
            p->process_batch(samples);
            const auto part = p->get_audio_buffer();
            for (size_t n = 0; n < samples; ++n) {
                out[n] += much * (*part)[n];
            }
        };
        add(pipe[0], make.even);
        add(pipe[1], make.even);
        const auto& speaks = pipe[(at + 1) % 2];

        double power = 0.0;
        for (const double v : out) {
            power += v * v / samples;
        }
        loud = std::min(1.0, 3.2 * std::sqrt(power));

        const size_t points = speaks->get_node_count();
        for (size_t i = 0; i < air.size(); ++i) {
            const auto here = speaks->get_node_output(i * (points - 1) / (air.size() - 1));
            const float swing = std::abs(here.value_or(0.0)) / marsh.blown;
            air[i] = air[i] + 0.12F * (swing - air[i]);
        }
        return out;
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

/** @brief One of those who live here. */
struct Body {
    glm::vec2 at { 0.0F };
    float high = 0.35F; ///< From the lowest to the highest, which is also its size and its colour
    float breath = 0.0F, period = 3.4F;
    float glow = 0.0F; ///< How loud it is heard, which is how bright it is

    float swell() const
    {
        return breath < 0.09F ? breath / 0.09F
            : breath < 0.5F   ? std::pow(1.0F - (breath - 0.09F) / 0.41F, 1.3F)
                              : 0.0F;
    }
};

/** @brief The marsh and who is in it. */
struct Marsh {
    std::vector<Body> bodies;
    float seconds = 0.0F;

    Marsh() { bodies.emplace_back(); }

    void live(float dt)
    {
        seconds += dt;
        for (auto& b : bodies) {
            b.breath = glm::fract(b.breath + dt / b.period);
        }
    }
};

/** @brief The players. The picture's clock decides, the sound's clock plays. */
struct Band {
    Horn horn { { 1.0, 0.03976, 137.886, 402.0, 0.316, 132.0F, 686.0F } };
    Echo echo;
    std::array<std::vector<double>, 2> heard;

    size_t next = 0;
    float wait = 0.0F, centre = marsh.centre;

    /** @brief Once a frame: who plays next, and which fingers go down. */
    void conduct(Marsh& m, float dt)
    {
        wait += dt;
        const bool may = true;
        const Entry& entry = written[next];
        if (may && wait > entry.after && !horn.plays) {
            wait = 0.0F;
            horn.take(entry.what, centre * std::exp2(entry.moved / 12.0F));
            next = (next + 1) % written.size();
        }
        horn.prepare();
        m.bodies[0].glow = std::max(1.0F * horn.loud, 0.09F * m.bodies[0].swell());
    }

    /** @brief A block of sound, in short pieces so that the breath can move. */
    void play(size_t samples)
    {
        heard = {};
        while (heard[0].size() < samples) {
            const size_t piece = std::min<size_t>(256, samples - heard[0].size());
            std::vector<double> send(piece);
            std::array ears { send, send };
            const auto part = horn.sound(piece);
            for (size_t n = 0; n < piece; ++n) {
                send[n] = 0.16 * part[n];
                ears[0][n] = ears[1][n] = 0.5 * part[n];
            }
            for (size_t n = 0; n < piece; ++n) {
                const auto after = echo.pass(send[n]);
                for (int e = 0; e < 2; ++e) {
                    heard[e].push_back(Kinesis::soft_limit(2.0 * ears[e][n] + 2.4 * after[e]));
                }
            }
        }
    }
};

/** @brief All the shaders are told, once a frame: you, the air in the horns, then every body. */
std::vector<glm::vec4> told(const Marsh& m, const Band& band)
{
    std::vector<glm::vec4> all;
    all.push_back({ 0.0F, 0.0F, 0.0F, 0.0F });
    all.push_back({ 0.0F, m.seconds, 0.0F, m.bodies.size() });
    for (int i = 0; i < 6; ++i) {
        const Horn& h = band.horn;
        for (int k = 0; k < 12; k += 4) {
            auto& four = all.emplace_back();
            for (int j = 0; j < 4; ++j) {
                four[j] = h.air[k + j];
            }
        }
    }
    for (int i = 0; i < 6; ++i) {
        all.push_back(glm::vec4(0.0F));
    }
    for (size_t i = 0; i < m.bodies.size(); ++i) {
        const Body& b = m.bodies[i];
        all.push_back({ b.at, b.glow, b.high });
        all.push_back({ 0.0F, 0.0F, 0.0F, 0.5F });
    }
    return all;
}

void compose()
{
    auto window = create_window({ .title = "One breath", .width = 2560, .height = 1440 });
    window->show();

    auto& m = make_persistent<Marsh>();
    auto& band = make_persistent<Band>();

    // The horns are blown on the clock of the sound.
    auto left = vega.AudioBuffer() | Audio[0];
    attach_quick_process([&band](const std::shared_ptr<Buffers::AudioBuffer>& buffer) {
        band.play(buffer->get_num_samples());
        buffer->get_data() = band.heard[0];
    }, left);

    auto right = vega.AudioBuffer() | Audio[1];
    attach_quick_process([&band](const std::shared_ptr<Buffers::AudioBuffer>& buffer) {
        buffer->get_data() = band.heard[1];
    }, right);

    auto& tells = make_persistent(told(m, band));
    schedule_metro(1.0 / 60.0, [&m, &band, &tells] {
        m.live(1.0F / 60.0F);
        band.conduct(m, 1.0F / 60.0F);
        tells = told(m, band);
    }, "conduct", Vruta::ProcessingToken::FRAME_ACCURATE);

    const auto view = Kinesis::look_at_perspective({ 0.0F, 0.17F, 0.42F }, { 0.0F, 0.075F, 0.0F },
        glm::radians(36.0F), aspect_ratio(window), 0.05F, 80.0F);
    const auto show = [&tells, view](const auto& drawn) {
        const auto renderer = drawn->get_render_processor();
        renderer->set_view_transform(view);
        renderer->set_cull_mode(Portal::Graphics::CullMode::NONE); // the view sets it too, so last
        renderer->add_binding("marsh", { 1, 0 });
        renderer->feed("marsh", [&tells] { return Kakshya::DataVariant(tells); });
    };

    // One round body, drawn as many times as there are bodies. The shader makes each its own.
    const auto round = [](float t) {
        return glm::vec2(std::sin(glm::pi<float>() * t), std::cos(glm::pi<float>() * t));
    };
    auto singers = vega.mint(StructureConfig::Instances {
        .prototype_mesh = Kinesis::generate_revolution(round, 160, 192),
        .transforms = std::vector(m.bodies.size(), glm::mat4(1.0F)),
        .render = { .target_window = window,
            .vertex_shader = "body.vert",
            .fragment_shader = "body.frag" },
    });
    singers->get_network()->get_slot(0).dirty = true; // send them again, now that it draws
    show(singers);
}
