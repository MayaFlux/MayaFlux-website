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
    int bodies = 140; ///< How many there are
    float half = 15.0F; ///< From the middle of the marsh to its edge
    float near = 4.0F; ///< How far a body notices the others
    float step = 1.35F; ///< How fast you walk
    float tall = 0.62F; ///< How high your eyes are
    float forgets = 0.006F; ///< How quickly the marsh calms down
    double rumble = 1.75; ///< How loud the ground is
    int reeds = 14000;
} marsh;

void settings()
{
    Config::get_global_stream_info().buffer_size = 256; // a breath can turn this often
}

enum How { Tongued, Tied, Bend, Growl, Fall, Split, Hard, Slap, Smack };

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
const Phrase sigh { { 0.0F, 2.7F, 0.3F } };
const Phrase cry { { 12.2F, 0.13F, 0.9F, Hard }, { 19.3F, 1.5F, 0.95F, Growl },
    { 15.0F, 0.75F, 0.7F, Fall } };
const Phrase knock { { 0.0F, 0.17F, 1.0F, Slap }, { 0.0F, 0.31F, 0.7F, Slap },
    { 3.2F, 0.12F, 1.0F, Slap } };
const Phrase kiss { { 10.1F, 0.22F, 1.0F, Smack }, { 5.1F, 0.3F, 0.7F, Smack } };

Phrase part(const Phrase& p, size_t from, size_t to)
{
    return { p.begin() + from, p.begin() + to };
}

Phrase slower(Phrase p, float by)
{
    for (auto& note : p) {
        note.seconds *= by;
        note.push *= 0.9F;
    }
    return p;
}

Phrase turned(Phrase p, float about)
{
    for (auto& note : p) {
        note.high = about - note.high;
    }
    return p;
}

/** @brief The theme's first four notes falling through four places, quicker each time. */
Phrase rush()
{
    Phrase p;
    float quick = 0.135F;
    for (const float from : { 12.2F, 8.0F, 5.1F, 1.0F }) {
        for (const float leap : { 0.0F, 3.2F, 10.1F, 8.0F }) {
            const How how = leap > 0.0F ? Tied : from > 8.0F && leap == 0.0F ? Hard : Tongued;
            p.push_back({ from + 0.62F * leap, quick, 0.5F + 0.02F * from, how });
            quick *= 0.955F;
        }
    }
    p.push_back({ -4.9F, 1.7F, 0.7F, Growl });
    return p;
}

/** @brief A low figure that stays and a high one that moves: one note changes each time round. */
Phrase circle()
{
    std::array ring { 0.0F, 15.1F, 3.2F, 12.2F, 0.0F, 17.0F };
    const std::vector<std::pair<int, float>> changes { { 3, 14.0F }, { 1, 17.0F }, { 2, 5.1F },
        { 5, 19.3F }, { 3, 15.1F }, { 4, 1.0F }, { 1, 20.4F }, { 5, 22.2F }, { 2, 6.9F } };
    Phrase p;
    for (size_t round = 0; round <= changes.size(); ++round) {
        for (size_t i = 0; i < ring.size(); ++i) {
            const How how = i % 2 ? Tied : Tongued;
            p.push_back({ ring[i], 0.118F - 0.0022F * round, 0.3F + 0.045F * round, how });
        }
        if (round < changes.size()) {
            ring[changes[round].first] = changes[round].second;
        }
    }
    p.push_back({ 24.0F, 0.9F, 0.9F, Fall });
    return p;
}

/** @brief One held note that comes apart into several on a single breath. */
Phrase split(float seconds, float push)
{
    return { { 0.0F, seconds, push, Split } };
}

/** @brief The six who play, from the lowest to the highest. */
enum Who { Bass, Bari, Tenor, Second, Alto, Soprano };

/** @brief What is played: how long after the one before, who, what, how far from the centre. */
struct Entry {
    float after;
    Who who;
    Phrase what;
    float moved = 0.0F;
};

const std::vector<Entry> written {
    // Said once, plainly. One begins it and another ends it.
    { 0.6F, Bari, sigh, -12.0F }, { 2.0F, Tenor, part(theme, 0, 4) },
    { 2.15F, Alto, part(theme, 4, 8) },
    { 2.5F, Bari, knock, -12.0F },
    // Turned over, then hurried, then hurried by another before the first is done.
    { 0.9F, Second, turned(part(theme, 0, 4), 8.0F) }, { 2.0F, Tenor, rush() },
    { 2.0F, Alto, part(rush(), 4, 17), 5.0F },
    // The circle. Under it held notes come apart, one after another, until it can only scream.
    { 2.4F, Tenor, split(5.0F, 1.0F) }, { 1.2F, Soprano, circle(), 7.0F },
    { 3.2F, Alto, split(4.2F, 0.9F) }, { 1.6F, Second, split(3.8F, 1.0F) },
    { 1.9F, Tenor, cry, -2.0F }, { 0.9F, Soprano, split(4.0F, 1.0F) },
    // What it was about, alone, and two kisses in the dark.
    { 5.0F, Tenor, slower(theme, 1.35F) }, { 3.6F, Bass, slower(sigh, 1.5F), -12.0F },
    { 3.4F, Alto, kiss },
};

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

/** @brief The four that split, each in a register of its own. */
const std::map<Who, Bore> crooked {
    { Second, { 2.816, 0.009177, 0.01562, 0.01197, 0.616, 0.055, 0.004032, 0.366, 3.704e-6,
          2125.0, 0.0009975, 360.5, 133.3, 0.0007409, 0.0252, 0.0704 } },
    { Tenor, { 1.134, 0.00459, 0.0, 0.00955, 0.762, 0.141, 0.0, 0.674, 0.0,
          3223.0, 0.000532, 814.0, 1046.0, 0.000198, 0.012, 0.7866 } },
    { Alto, { 0.519, 0.00221, 0.00347, 0.006605, 0.626, 0.151, 0.0, 0.302, 2.962e-8,
          3691.0, 0.0002255, 6458.0, 5944.0, 4.225e-5, 0.006, 2.146 } },
    { Soprano, { 0.1212, 0.001563, 0.01393, 0.002398, 0.694, 0.093, 0.0001215, 0.541, 0.0,
          4443.0, 0.0001315, 3433.0, 933.3, 1.691e-5, 0.00324, 1.966 } }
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
    std::optional<Bore> bore;
    std::shared_ptr<DuctNetwork> torn;
    std::string name;
    Phrase line;
    float centre = 0.0F;
    int body = -1;
    std::atomic<bool> plays { false };
    std::array<std::atomic<float>, 2> ear {};
    Note note { 0.0F, 1.0F, 0.0F };
    std::atomic<size_t> at { 0 }; ///< Notes begun
    size_t ready = 0;
    std::atomic<float> since { 0.0F };
    float loud = 0.0F;
    std::array<float, 12> air {}; ///< How hard it swings, all along the pipe
    double wave = 0.0;

    Horn(const Make& made, bool straight, std::optional<Bore> bad)
        : make(made)
        , bore(bad)
        , name("horn at " + std::to_string(made.low))
    {
        const double w = 0.001 * make.wide;
        const std::vector<double> widening = straight
            ? std::vector { 8.0 * w, 8.0 * w }
            : std::vector { 7.2 * w, 7.8 * w, 12.0 * w, 22.0 * w };
        for (auto& p : pipe) {
            p = vega.DuctNetwork(length(make.low), widening) | Audio[0];
            place(p);
            p->set({ .scale = 2.0 * make.even, .pressure = 0.0, .noise = 0.002,
                .noise_cutoff = 1500.0, .reed_area = 1.46e-4,
                .closing_pressure = marsh.blown });
        }
        if (bore) {
            torn = bore->build(0.03, 2.0 * bore->even) | Audio[0];
            place(torn);
        }
    }

    /** @brief The length a pitch needs, which is a little less than half its wave. */
    double length(double hz) const { return make.wave / hz - make.less - make.bend / (hz * hz); }

    void finger(size_t next)
    {
        const float hz = centre * std::exp2(line[next].high / 12.0F);
        ready = pipe[next % 2]->set_length(length(std::clamp(hz, make.low, make.high))) ? next
                                                                                         : ready;
    }

    /** @brief Once a frame: finger the next note, when the pipe that rests has died away. */
    void prepare()
    {
        const size_t next = at;
        if (plays && next < line.size() && next != ready && since > 0.03F) {
            finger(next);
        }
    }

    /** @brief How much of a pipe reaches each speaker, read at every block. */
    void place(const std::shared_ptr<DuctNetwork>& p)
    {
        const auto share = [this](int e) {
            return Kinesis::TimeMap { .fn = [this, e](double) { return ear[e].load(); } };
        };
        route_network(p, { { 0, share(0) }, { 1, share(1) } },
            std::numeric_limits<double>::infinity());
    }

    void begin(const Note& next)
    {
        note = next;
        since = 0.0F;
        at = at + 1;
    }

    /** @brief Take a phrase, moved by octaves to where this horn can play it, and play it. */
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

        schedule_pattern(line, [this](const Note& n) { begin(n); }, lengths_of(line),
            [this] { plays = false; }, name);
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
        const float rough = note.how == Growl ? map_clamped(t, 0.1F, 0.4F, 0.0F, 1.0F) : 0.0F;
        if (note.how == Fall) {
            full *= 1.0F - 0.45F * u;
            lip = 0.9F * (1.0F - u);
        }
        float push = (0.37F + full + 0.1F * rough) * (1.0F + 0.1F * rough * std::sin(170.0F * t));
        float hiss = 0.002F + (holds ? 0.007F * u * u : 0.0F) + 0.006F * rough;
        // The tongue lets go of a breath already waiting, or slaps the reed shut on nothing.
        // A smack is breath drawn back, and then released.
        if (note.how == Hard && t < 0.035F) {
            push = 0.95F;
            quick = 0.001F;
            hiss = 0.05F;
        } else if (note.how == Slap) {
            push = t < 0.011F ? 1.3F * note.push : 0.0F;
            quick = t < 0.011F ? 0.001F : 0.004F;
        } else if (note.how == Smack) {
            push = t < 0.016F ? -0.9F * note.push : t < 0.022F ? 0.9F * note.push : 0.0F;
            quick = 0.001F;
            hiss = t < 0.022F ? 0.05F : 0.0F;
        }

        for (size_t i = 0; i < 2; ++i) {
            const bool on = plays && at > 0 && note.how != Split && i == (at + 1) % 2;
            const double much = note.how == Slap || note.how == Smack ? 3.0 : 1.0;
            pipe[i]->set({ .scale = 2.0 * make.even * much,
                .pressure = on ? marsh.blown * push * (1.0F + shake) : 0.0,
                .smoothing = on ? quick : 0.03F,
                .resonance = 2300.0 + 500.0 * lip,
                .reed_damping = 9000.0 - 4600.0 * rough,
                .noise = hiss,
                .lip = std::clamp(lip + 2.5F * shake, 0.0F, 1.0F) });
        }
        if (torn) {
            // It starts whole, and more breath pulls it apart.
            const bool on = plays && at > 0 && note.how == Split;
            const double breath = 0.47 + 0.47 * note.push * std::pow(u, 0.8F);
            torn->set({ .pressure = on ? bore->closing * breath : 0.0,
                .smoothing = on ? 0.05 : 0.02,
                .resonance = bore->resonance * (1.0 + 0.1 * std::sin(2.3F * t)) });
        }
    }

    /** @brief The pipe that sounds now. */
    const DuctNetwork& speaks() const
    {
        if (note.how == Split) {
            return *torn;
        }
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

/** @brief You: where you stand, where you look, and how fast you go. */
struct You {
    glm::vec2 at { -9.0F, 9.0F }, ahead { 0.0F };
    float pace = 0.0F, still = 0.0F;

    bool walks() const { return pace > 0.15F; }

    /** @brief Follow your eyes, wherever the keys and the mouse have taken them. */
    void look(const glm::mat4& eyes, float dt)
    {
        const glm::vec2 now { eyes[3].x, eyes[3].z };
        pace = Kinesis::damp(pace, glm::distance(now, at) / dt, 0.4F, dt);
        still = walks() ? 0.0F : still + dt;
        at = now;
        ahead = -glm::normalize(glm::vec2(eyes[2].x, eyes[2].z));
    }
};

struct Body;

/** @brief The marsh, and who is in it. The fabric knows who is near whom. */
struct Marsh {
    std::shared_ptr<Nexus::Fabric> fabric = create_fabric("marsh");
    std::vector<std::shared_ptr<Body>> bodies;
    You you;
    float temper = 0.0F; ///< Walking raises it, and it hardly forgets. Everything here reads it.
    float closed = 0.0F; ///< How much of the round about you is taken
    float seconds = 0.0F;

    /** @brief The place itself: what your steps do to it, and how near they all are to you. */
    void live(std::span<const Kinesis::QueryResult> near, float dt)
    {
        seconds += dt;
        temper += dt * 0.17F * std::min(1.0F, you.pace) * (1.0F - temper);
        temper -= dt * marsh.forgets * temper;
        float round = -1.0F; // you are nearest to yourself
        for (const auto& hit : near) {
            round += std::exp(-hit.distance_sq / 6.0F);
        }
        closed = Kinesis::damp(closed, std::clamp(0.2F * round, 0.0F, 1.0F), 1.25F, dt);
    }
};

/** @brief One of those who live here. It is an agent: it perceives whoever is near, and moves. */
struct Body : Nexus::Agent {
    Marsh& m;
    glm::vec2 at;
    float high; ///< From the lowest to the highest, which is also its size and its colour
    float breath, period;
    float way; ///< Where it is heading
    float bold; ///< How soon it trusts you
    float flaw; ///< How far it is from perfect
    float glow = 0.0F; ///< How loud it is heard, which is how bright it is
    float alarm = 0.0F, sings = 0.0F;
    glm::vec2 speed { 0.0F };

    Body(Marsh& in, int i)
        : Agent(marsh.near)
        , m(in)
        , at(marsh.half * (2.0F * Kinesis::Stochastic::additive_recurrence(i) - 1.0F))
        , high((i % 6 + 0.2F + 0.6F * some(i, 1)) / 6.0F)
        , breath(some(i, 2))
        , period(2.3F + 2.3F * some(i, 3))
        , way(glm::two_pi<float>() * some(i, 4))
        , bold(0.2F + 0.8F * some(i, 5))
        , flaw(glm::smoothstep(0.62F, 0.95F, some(i, 6)))
    {
        stand();
    }

    static float some(int i, int of) { return Kinesis::Stochastic::hashed_unit(i, of); }
    void stand() { set({ .position = glm::vec3(at.x, 0.0F, at.y) }); }

    float swell() const
    {
        return breath < 0.09F ? breath / 0.09F
            : breath < 0.5F   ? std::pow(1.0F - (breath - 0.09F) / 0.41F, 1.3F)
                              : 0.0F;
    }

    /** @brief What one of them does with whoever is near it, and with you. */
    void invoke_perception(const Nexus::PerceptionContext& ctx) override
    {
        const float dt = 1.0F / 60.0F;
        const You& you = m.you;
        float push = 0.0F, weight = 0.0F;
        glm::vec2 pull { 0.0F };
        for (const auto& hit : ctx.spatial_results) {
            const auto other = std::dynamic_pointer_cast<Body>(m.fabric->get_agent(hit.id));
            if (!other || other.get() == this) {
                continue;
            }
            const float away = std::sqrt(hit.distance_sq) + 0.001F;
            const float close = 1.0F - away / marsh.near;
            push += close * std::sin(glm::two_pi<float>() * (breath - other->breath));
            weight += close;
            if (away < 1.1F) {
                pull -= 5.0F * (1.1F - away) / away * (other->at - at);
            }
        }
        // It draws its breath away from theirs, so near ones take turns.
        const float before = breath;
        breath += dt / period * (1.0F + 1.6F * push / (1.0F + 0.5F * weight));
        breath = glm::fract(breath);
        if (breath < before - 0.5F) {
            way += 0.7F * std::sin(9.0F * way + m.seconds);
        }

        const glm::vec2 to = you.at - at;
        const float away = glm::length(to) + 0.001F;
        const glm::vec2 toward = to / away;
        const float fright = std::exp(-away * away / 30.0F) * std::min(1.0F, you.pace);
        alarm = std::max(alarm, std::min(1.0F, 1.6F * fright));
        alarm -= dt * (0.09F + 0.22F * bold) * (you.still > 1.0F ? 1.6F : 0.5F) * alarm;
        const float calm = std::clamp(1.25F - 2.5F * alarm, 0.0F, 1.0F);
        sings = swell() * calm;

        // Once you have been still, it comes to look at you.
        const float trust = std::clamp(0.25F * you.still - 1.0F + 0.6F * bold, 0.0F, 1.0F);
        const float drawn = away < 13.0F ? trust * calm : 0.0F;
        const float hold = 1.35F + 1.5F * (1.0F - bold) * (1.0F - 0.6F * m.temper);
        const float want = std::clamp(2.5F * (away - hold), -1.5F, 1.0F);
        // A dozen close the round, and the others wait outside it.
        const float room = away < 2.6F ? 1.0F : std::clamp(1.9F - 2.6F * m.closed, 0.0F, 1.0F);
        pull += 1.3F * drawn * room * want * sings * toward;

        // It comes while it is dark. When it lights up you see how near that has become.
        const float waits = std::clamp((you.still - 0.6F) / 1.5F, 0.0F, 1.0F);
        const float dark = away < 11.0F ? 1.0F - std::min(1.0F, 3.0F * glow) : 0.0F;
        pull += 1.3F * m.temper * dark * waits * room * want * toward;

        // The timid give way to you. The bold put out their light, and you go round them.
        pull -= 7.0F * fright * alarm * (1.0F - 0.75F * bold * m.temper) * toward;
        if (away < 1.15F) {
            pull -= 12.0F * (1.15F - away) * toward;
        }
        const glm::vec2 on { std::cos(way), std::sin(way) };
        pull += 0.9F * sings * (1.0F - 0.8F * drawn) * on;
        pull -= 0.2F * glm::vec2(glm::greaterThan(glm::abs(at), glm::vec2(marsh.half))) * at;
        speed += dt * (pull - 1.5F * speed);
        at += dt * speed;
        stand();
    }
};

/** @brief The players, and the air and the ground they are heard through. */
struct Band {
    /** @brief It comes first, so that every pipe has its breath before it plays. */
    std::shared_ptr<RelationNetwork> lungs = vega.RelationNetwork() | Audio[0];

    std::array<Horn, 6> horns { {
        { { 1.0, 0.0308, 88.447, 98.9, 1.439, 63.0F, 353.0F }, true, {} },
        { { 1.15, 0.02971, 134.333, 211.6, 0.362, 91.0F, 511.0F }, false, {} },
        { { 1.0, 0.03976, 137.886, 402.0, 0.316, 132.0F, 686.0F }, false, crooked.at(Tenor) },
        { { 1.0, 0.04122, 138.612, 524.3, 0.305, 144.0F, 727.0F }, false, crooked.at(Second) },
        { { 0.92, 0.05116, 143.979, 1251.5, 0.33, 194.0F, 906.0F }, false, crooked.at(Alto) },
        { { 0.85, 0.06324, 149.864, 2162.8, 0.318, 271.0F, 814.0F }, false, crooked.at(Soprano) },
    } };
    Echo echo;
    Rumble rumble;
    std::atomic<float> warm { 0.0F };
    std::array<std::vector<double>, 2> after; ///< What the place adds to the horns, for each ear

    /** @brief The body that plays: near, ahead of you, unafraid, and of the right voice. */
    static int choose(const Marsh& m, const Entry& entry)
    {
        const auto cost = [&](int i) {
            const Body& b = *m.bodies[i];
            const glm::vec2 to = b.at - m.you.at;
            const float away = glm::length(to) + 0.01F;
            const float aside = 1.0F - glm::dot(to / away, m.you.ahead);
            const float whole = entry.what[0].how == Split ? 1.0F - b.flaw : 0.0F;
            return std::abs(away - 3.2F) + 2.5F * aside + 9.0F * b.alarm + 5.0F * whole;
        };
        const auto voices = std::views::iota(0, marsh.bodies / 6)
            | std::views::transform([&](int i) { return 6 * i + entry.who; });
        return *std::ranges::min_element(voices, {}, cost);
    }

    /** @brief Break off whoever plays near you. True if the last to begin had hardly begun. */
    bool hush(const Marsh& m, Who last)
    {
        bool again = false;
        for (auto& h : horns) {
            if (h.plays && glm::distance(m.bodies[h.body]->at, m.you.at) < 9.0F) {
                again |= &h == &horns[last] && 2 * h.at < h.line.size() + 1 && h.since < 0.5F;
                cancel_task(h.name);
                h.plays = false;
            }
        }
        return again;
    }

    /** @brief Once a frame: fingers, where each horn is heard from, and who is lit by it. */
    void attend(Marsh& m, float dt)
    {
        std::vector<float> lit(m.bodies.size());
        for (auto& h : horns) {
            h.prepare();
            h.listen(dt);
            if (h.body >= 0) {
                lit[h.body] = std::max(lit[h.body], h.loud);
                place(h, m);
            }
        }
        for (size_t i = 0; i < m.bodies.size(); ++i) {
            auto& b = *m.bodies[i];
            const float to = std::max(lit[i], 0.09F * b.sings);
            b.glow = Kinesis::damp_asymmetric(b.glow, to, 0.01F, 0.043F, dt);
        }
        warm = 0.6F * m.temper + 0.4F * m.closed;
    }

    /** @brief How much of a horn reaches each ear. However far away, it is never lost. */
    static void place(Horn& h, const Marsh& m)
    {
        const glm::vec2 to = m.bodies[h.body]->at - m.you.at;
        const float away = glm::length(to) + 0.001F;
        const float side = glm::dot(to / away, glm::vec2(-m.you.ahead.y, m.you.ahead.x));
        const float far = std::max(1.5F / (0.5F + 0.16F * away * away), 0.6F);
        h.ear[0] = far * std::sqrt(0.5F * (1.0F - 0.85F * side));
        h.ear[1] = far * std::sqrt(0.5F * (1.0F + 0.85F * side));
    }

    /** @brief Once a block: every horn breathes, for the block to come. */
    void breathe(float dt)
    {
        for (auto& h : horns) {
            h.blow(dt);
        }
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
        for (const auto& h : horns) {
            std::ranges::for_each(h.pipe, add);
            if (h.torn) {
                add(h.torn);
            }
        }
        after.fill(std::vector<double>(samples));
        rumble.pass(after, send, warm);
        for (size_t n = 0; n < samples; ++n) {
            const auto far = echo.pass(send[n]);
            for (int e = 0; e < 2; ++e) {
                after[e][n] = 2.0 * after[e][n] + 2.4 * far[e];
            }
        }
    }
};

/** @brief The piece, from its first entry to its last, and what your steps do to it. */
Vruta::GraphicsRoutine perform(const Marsh& m, Band& band)
{
    auto& promise = co_await Kriya::GetGraphicsPromise {};
    float centre = marsh.centre;
    size_t at = 0, last = 0;
    while (!promise.should_terminate) {
        // The pause before it. If you walk, it is over: somebody has been waiting to speak.
        for (float waited = 0.0F; waited < written[at].after && !m.you.walks();) {
            if (promise.should_terminate) {
                co_return;
            }
            co_await Kriya::FrameDelay { 1 };
            waited += 1.0F / 60.0F;
        }
        // Nobody begins until you have been still. A phrase you broke off early is begun again.
        while (m.you.still < 2.6F || band.horns[written[at].who].plays) {
            if (promise.should_terminate) {
                co_return;
            }
            if (m.you.walks() && band.hush(m, written[last].who)) {
                at = last;
            }
            co_await Kriya::FrameDelay { 1 };
        }
        const Entry& entry = written[at];
        Horn& horn = band.horns[entry.who];
        horn.body = Band::choose(m, entry);
        horn.take(entry.what, centre * std::exp2(entry.moved / 12.0F));
        last = at;
        at = (at + 1) % written.size();
        if (at == 0) { // the next time through it stands somewhere else
            centre *= std::exp2((centre > marsh.centre ? -4.9F : 3.2F) / 12.0F);
        }
    }
}

/** @brief What the shaders are told, once a frame. Their side of it is in marsh.glsl. */
struct Told {
    std::vector<glm::vec4> place, bodies;
    std::vector<float> air;
    std::vector<glm::vec4> bores; ///< The bulge and the dent of the pipe each horn is bad at

    void tell(const Marsh& m, const Band& band)
    {
        place = { { m.you.at, m.you.ahead }, { m.temper, m.seconds, m.closed, marsh.bodies } };
        air.clear();
        bores.clear();
        for (const Horn& h : band.horns) {
            air.insert(air.end(), h.air.begin(), h.air.end());
            const Bore b = h.bore.value_or(Bore { .base = 1.0, .bulge = 1.0, .where = 0.6,
                .dent = 0.3, .there = 0.3 });
            bores.emplace_back(b.bulge / b.base, b.where, b.dent / b.base, b.there);
        }
        bodies.clear();
        for (int i = 0; i < marsh.bodies; ++i) {
            const Body& b = *m.bodies[i];
            const float horn = i % 6 + (band.horns[i % 6].body == i ? 0.5F : 0.0F);
            bodies.emplace_back(b.at, b.glow, b.high);
            bodies.emplace_back(b.speed, b.flaw, horn);
        }
    }
};

void compose()
{
    auto window = create_window({ .title = "The whole marsh", .width = 2560, .height = 1440 });
    window->show();

    auto& m = make_persistent<Marsh>();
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

    // W, A, S and D walk, and the right button looks round. Your eyes stay at one height.
    const glm::vec3 start(m.you.at.x, marsh.tall, m.you.at.y);
    const Kinesis::NavigationConfig eyes {
        .initial_eye = start,
        .initial_target = start + glm::vec3(0.72F, -0.17F, -0.69F),
        .fov_radians = glm::radians(58.0F),
        .near_plane = 0.05F,
        .far_plane = 80.0F,
        .move_speed = marsh.step,
    };
    const auto flies = bind_fly_preset(window, eyes).first;
    auto you = make_persistent_shared<Nexus::Locus>(eyes, 6.0F,
        [&m](const Nexus::PerceptionContext& ctx) { m.live(ctx.spatial_results, 1.0F / 60.0F); },
        [](const Nexus::InfluenceContext&) { });
    you->follow([flies] {
        auto [stands, lens] = flies->read();
        const glm::vec3 edge(marsh.half, marsh.tall, marsh.half);
        const auto here = glm::clamp(glm::vec3(stands[3]), edge * glm::vec3(-1, 1, -1), edge);
        stands[3] = glm::vec4(here, 1.0F);
        return Kinesis::Viewpoint { stands, lens };
    });

    // Everyone senses everyone near, and you, on the clock of the picture.
    m.fabric->wire(you).finalise();
    for (int i = 0; i < marsh.bodies; ++i) {
        m.bodies.push_back(make_persistent_shared<Body>(m, i));
        m.fabric->wire(m.bodies[i]).finalise();
    }
    m.fabric->commit_every(1.0 / 60.0, Vruta::ProcessingToken::FRAME_ACCURATE);

    auto& tells = make_persistent<Told>();
    tells.tell(m, band);
    schedule_metro(1.0 / 60.0, [&m, &band, &tells, you] {
        m.you.look(you->view()->read().first, 1.0F / 60.0F);
        band.attend(m, 1.0F / 60.0F);
        tells.tell(m, band);
    }, "attend", Vruta::ProcessingToken::FRAME_ACCURATE);
    schedule_task("score", perform(m, band));

    const auto show = [&tells, you](const auto& drawn) {
        const auto renderer = drawn->get_render_processor();
        you->add_view_target(renderer);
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

    // One round body, drawn as many times as there are bodies. The shader makes each its own.
    const auto round = [](float t) {
        return glm::vec2(std::sin(glm::pi<float>() * t), std::cos(glm::pi<float>() * t));
    };
    auto singers = vega.mint(StructureConfig::Instances {
        .prototype_mesh = Kinesis::generate_revolution(round, 48, 64),
        .transforms = std::vector(marsh.bodies, glm::mat4(1.0F)),
        .render = { .target_window = window,
            .vertex_shader = "body.vert.spv",
            .fragment_shader = "body.frag.spv" },
    });
    singers->get_network()->get_slot(0).dirty = true; // send it again, now that it draws
    show(singers);

    // One blade, and the shader plants it fourteen thousand times.
    std::vector<glm::vec3> along;
    for (int i = 0; i <= 10; ++i) {
        along.emplace_back(0.0F, i / 10.0F, 0.0F);
    }
    auto reeds = vega.mint(StructureConfig::Instances {
        .prototype_mesh = Kinesis::generate_tube(along, [](float) { return 1.0F; }, 5),
        .transforms = std::vector(marsh.reeds, glm::mat4(1.0F)),
        .render = { .target_window = window,
            .vertex_shader = "reed.vert.spv",
            .fragment_shader = "reed.frag.spv" },
    });
    reeds->get_network()->get_slot(0).dirty = true;
    show(reeds);

    show(vega.mint(StructureConfig::Object {
        .mesh = Kinesis::generate_box(glm::vec3(0.0F), glm::vec3(38.0F)),
        .render = { .target_window = window,
            .vertex_shader = "ground.vert.spv",
            .fragment_shader = "sky.frag.spv" },
    }));
}
