#include "MayaFlux/MayaFlux.hpp"

using MayaFlux::Nodes::Network::DuctNetwork;

void settings()
{
}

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

enum How { Tongued, Tied, Bend, Growl, Fall, Split, Hard, Slap, Smack };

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
Phrase run()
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
    { 0.9F, Second, turned(part(theme, 0, 4), 8.0F) }, { 2.0F, Tenor, run() },
    { 2.0F, Alto, part(run(), 4, 17), 5.0F },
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
    double length, base, flare, bulge, where, wide, dent, there, mouth;
    double closing, opening, resonance, damping, area, reed, even;

    double radius(double x) const
    {
        const double u = x / length, out = (u - where) / wide, in = (u - there) / 0.05;
        const double bent = bulge * std::exp(-out * out) - dent * std::exp(-in * in);
        return std::clamp(base + flare * x + bent, 0.0016, 0.06);
    }

    std::shared_ptr<DuctNetwork> build(double smoothing) const
    {
        const auto shape = [bore = *this](double x) { return bore.radius(x); };
        std::shared_ptr<DuctNetwork> pipe = vega.DuctNetwork(length, shape);
        if (mouth > 0.0 && !pipe->set_mouth_volume(mouth)) {
            MF_PRINT("This pipe keeps its plain mouth");
        }
        pipe->set({ .scale = 1.0, .pressure = 0.0, .smoothing = smoothing,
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

    // The picture's clock hands over a line, and fingers each next note on the pipe that rests.
    Phrase line;
    float centre = 0.0F;
    size_t ready = 0;
    std::atomic<bool> plays { false };
    std::atomic<bool> hush { false };
    int body = -1;
    std::array<std::atomic<float>, 2> ear {};
    std::atomic<float> clear { 0.5F };

    // The sound's clock goes along the line.
    std::atomic<size_t> at { 0 };
    std::atomic<float> since { 0.0F }, loud { 0.0F };
    std::array<std::atomic<float>, 12> air {}; ///< How hard it swings, all along the pipe
    Note note {};
    float left = 0.0F;
    double wave = 0.0;
    std::array<double, 2> gain {}, dull {};

    double length(double hz) const { return make.wave / hz - make.less - make.bend / (hz * hz); }

    Horn(const Make& made, bool straight, std::optional<Bore> bad)
        : make(made)
        , bore(bad)
    {
        const double w = 0.001 * make.wide;
        const std::vector<double> widening = straight
            ? std::vector { 8.0 * w, 8.0 * w }
            : std::vector { 7.2 * w, 7.8 * w, 12.0 * w, 22.0 * w };
        for (auto& p : pipe) {
            p = vega.DuctNetwork(length(make.low), widening);
            p->set({ .scale = 1.0, .pressure = 0.0, .noise = 0.002, .noise_cutoff = 1500.0,
                .reed_area = 1.46e-4, .closing_pressure = marsh.blown });
        }
        if (bore) {
            torn = bore->build(0.03);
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
        if (hush.exchange(false)) {
            plays = false;
            left = 0.0F;
        }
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
        float rough = 0.0F;
        if (note.how == Growl) {
            rough = std::clamp((t - 0.1F) / 0.3F, 0.0F, 1.0F);
        }
        if (note.how == Fall) {
            much *= 1.0F - 0.45F * u;
            lip = 0.9F * (1.0F - u);
        }
        float push = (0.37F + much + 0.1F * rough) * (1.0F + 0.1F * rough * std::sin(170.0F * t));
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
            const bool on = plays && note.how != Split && i == (at - 1) % 2;
            pipe[i]->set({ .pressure = on ? marsh.blown * push * (1.0F + shake) : 0.0,
                .smoothing = on ? quick : 0.03F,
                .resonance = 2300.0 + 500.0 * lip,
                .reed_damping = 9000.0 - 4600.0 * rough,
                .noise = hiss,
                .lip = std::clamp(lip + 2.5F * shake, 0.0F, 1.0F) });
        }
        if (torn) {
            // It starts whole, and more breath pulls it apart.
            const bool on = plays && note.how == Split;
            const double breath = 0.47 + 0.47 * note.push * std::pow(u, 0.8F);
            torn->set({ .pressure = on ? bore->closing * breath : 0.0,
                .smoothing = on ? 0.05 : 0.02,
                .resonance = bore->resonance * (1.0 + 0.1 * std::sin(2.3F * t)) });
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
        const double much = make.even * (note.how == Slap || note.how == Smack ? 3.0 : 1.0);
        add(pipe[0], much);
        add(pipe[1], much);
        if (torn) {
            add(torn, bore->even);
        }
        const auto& speaks = note.how == Split ? torn : pipe[(at + 1) % 2];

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

/** @brief The ground: two long crooked pipes, two octaves down, and what they set ringing. */
struct Rumble {
    std::array<Bore, 2> bore { {
        { 3.413, 0.0113, 0.00386, 0.03263, 0.217, 0.129, 0.0, 0.351, 3.641e-6,
          5565.0, 0.001062, 1099.0, 477.2, 0.0009812, 0.03, 0.0343 },
        { 1.158, 0.01155, 0.0, 0.01978, 0.585, 0.065, 0.0, 0.712, 3.865e-6,
          2727.0, 0.0004994, 182.7, 171.8, 0.0005276, 0.0264, 0.4788 }
    } };
    std::array<std::shared_ptr<DuctNetwork>, 2> pipe { bore[0].build(0.6), bore[1].build(0.6) };

    /** @brief A place where it rings, and where in its swing it is. */
    struct Mode {
        std::complex<double> turn, at;
        double takes;
    };
    std::vector<Mode> modes;
    std::array<double, 2> soft {}, before {};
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
        pipe[i]->process_batch(samples / 4);
        const auto slow = pipe[i]->get_audio_buffer();
        std::vector<double> out(samples);
        for (size_t n = 0; n < samples; ++n) {
            const double from = n < 4 ? before[i] : (*slow)[n / 4 - 1];
            out[n] = glm::mix(from, (*slow)[n / 4], (n % 4 + 1) / 4.0);
        }
        before[i] = slow->back();
        return out;
    }

    /** @brief Add it to both ears. What the horns have just played rings in it as well. */
    void pass(std::array<std::vector<double>, 2>& ears, std::vector<double>& echo, double warm)
    {
        const size_t samples = echo.size();
        seconds += samples / 48000.0;
        heat += 0.01 * (warm - heat);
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
                soft[i] += open * (bore[i].even * x[i][n] - soft[i]);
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

/** @brief One of those who live here. */
struct Body {
    glm::vec2 at { 0.0F };
    float high = 0.35F; ///< From the lowest to the highest, which is also its size and its colour
    float breath = 0.0F, period = 3.4F;
    float glow = 0.0F; ///< How loud it is heard, which is how bright it is
    glm::vec2 speed { 0.0F };
    float way = 0.0F; ///< Where it is heading
    float bold = 0.0F; ///< How soon it trusts you
    float alarm = 0.0F, sings = 0.0F;
    float flaw = 0.0F; ///< How far it is from perfect

    float swell() const
    {
        return breath < 0.09F ? breath / 0.09F
            : breath < 0.5F   ? std::pow(1.0F - (breath - 0.09F) / 0.41F, 1.3F)
                              : 0.0F;
    }
};

/** @brief You: where you stand, where you look, and how fast you go. */
struct You {
    glm::vec2 at { -9.0F, -9.0F };
    float face = 0.76F, pace = 0.0F, still = 0.0F;
    glm::vec2 keys { 0.0F }; ///< Ahead and aside
    float turns = 0.0F;

    glm::vec2 ahead() const { return { std::cos(face), std::sin(face) }; }

    void walk(float dt)
    {
        face -= turns;
        turns = 0.0F;
        const glm::vec2 way = keys.x * ahead() + keys.y * glm::vec2(ahead().y, -ahead().x);
        const float wants = glm::length(way) > 0.0F ? marsh.step : 0.0F;
        pace += std::min(1.0F, 2.5F * dt) * (wants - pace);
        if (wants > 0.0F) {
            heading = glm::normalize(way);
        }
        at = glm::clamp(at + dt * pace * heading, -marsh.half, marsh.half);
        still = pace < 0.15F ? still + dt : 0.0F;
    }

private:
    glm::vec2 heading { 0.0F };
};

/** @brief The marsh and who is in it. */
struct Marsh {
    std::vector<Body> bodies;
    You you;
    std::map<uint32_t, size_t> known; ///< Which body an entity is
    float temper = 0.0F; ///< Walking raises it, and it hardly forgets. Everything here reads it.
    float closed = 0.0F, round = 0.0F; ///< How much of the round about you is taken
    float seconds = 0.0F;

    Marsh()
    {
        // Numbers that never fall into step scatter them evenly.
        const auto some = [](int i, double step) -> float {
            return glm::fract(0.5 + (i + 1) * step);
        };
        for (int i = 0; i < marsh.bodies; ++i) {
            Body b;
            b.high = (i % 6 + 0.2F + 0.6F * some(i, 0.4142)) / 6.0F;
            b.breath = some(i, 0.7321);
            b.period = 2.3F + 2.3F * some(i, 0.2361);
            b.at = marsh.half * (2.0F * glm::vec2(some(i, 0.7549), some(i, 0.5698)) - 1.0F);
            b.way = glm::two_pi<float>() * some(i, 0.8192);
            b.bold = 0.2F + 0.8F * some(i, 0.6711);
            b.flaw = glm::smoothstep(0.62F, 0.95F, some(i, 0.3028));
            bodies.push_back(b);
        }
    }

    /** @brief What one of them does with whoever is near it, and with you. */
    void live(Body& b, std::span<const Kinesis::QueryResult> near, float dt)
    {
        float push = 0.0F, weight = 0.0F;
        glm::vec2 pull { 0.0F };
        for (const auto& hit : near) {
            const auto found = known.find(hit.id);
            if (found == known.end() || &bodies[found->second] == &b) {
                continue;
            }
            const Body& other = bodies[found->second];
            const float away = std::sqrt(hit.distance_sq) + 0.001F;
            const float close = 1.0F - away / marsh.near;
            push += close * std::sin(glm::two_pi<float>() * (b.breath - other.breath));
            weight += close;
            if (away < 1.1F) {
                pull -= 5.0F * (1.1F - away) / away * (other.at - b.at);
            }
        }
        // It draws its breath away from theirs, so near ones take turns.
        const float before = b.breath;
        b.breath += dt / b.period * (1.0F + 1.6F * push / (1.0F + 0.5F * weight));
        b.breath = glm::fract(b.breath);
        if (b.breath < before - 0.5F) {
            b.way += 0.7F * std::sin(9.0F * b.way + seconds);
        }

        const glm::vec2 to = you.at - b.at;
        const float away = glm::length(to) + 0.001F;
        const glm::vec2 toward = to / away;
        const float fright = std::exp(-away * away / 30.0F) * std::min(1.0F, you.pace);
        b.alarm = std::max(b.alarm, std::min(1.0F, 1.6F * fright));
        b.alarm -= dt * (0.09F + 0.22F * b.bold) * (you.still > 1.0F ? 1.6F : 0.5F) * b.alarm;
        const float calm = std::clamp(1.25F - 2.5F * b.alarm, 0.0F, 1.0F);
        b.sings = b.swell() * calm;

        // Once you have been still, it comes to look at you.
        const float trust = std::clamp(0.25F * you.still - 1.0F + 0.6F * b.bold, 0.0F, 1.0F);
        const float drawn = away < 13.0F ? trust * calm : 0.0F;
        const float hold = 1.35F + 1.5F * (1.0F - b.bold) * (1.0F - 0.6F * temper);
        const float want = std::clamp(2.5F * (away - hold), -1.5F, 1.0F);
        // A dozen close the round, and the others wait outside it.
        const float room = away < 2.6F ? 1.0F : std::clamp(1.9F - 2.6F * closed, 0.0F, 1.0F);
        pull += 1.3F * drawn * room * want * b.sings * toward;

        // It comes while it is dark. When it lights up you see how near that has become.
        const float waits = std::clamp((you.still - 0.6F) / 1.5F, 0.0F, 1.0F);
        const float dark = away < 11.0F ? 1.0F - std::min(1.0F, 3.0F * b.glow) : 0.0F;
        pull += 1.3F * temper * dark * waits * room * want * toward;

        // The timid give way to you. The bold put out their light, and you go round them.
        pull -= 7.0F * fright * b.alarm * (1.0F - 0.75F * b.bold * temper) * toward;
        if (away < 1.15F) {
            pull -= 12.0F * (1.15F - away) * toward;
        }
        const glm::vec2 way { std::cos(b.way), std::sin(b.way) };
        pull += 0.9F * b.sings * (1.0F - 0.8F * drawn) * way;
        pull -= 0.2F * glm::vec2(glm::greaterThan(glm::abs(b.at), glm::vec2(marsh.half))) * b.at;
        b.speed += dt * (pull - 1.5F * b.speed);
        b.at += dt * b.speed;
    }
};

/** @brief The players. The picture's clock decides, the sound's clock plays. */
struct Band {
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
    std::array<std::vector<double>, 2> heard;

    size_t next = 0;
    float wait = 0.0F, centre = marsh.centre;

    /** @brief The body that plays: near, ahead of you, unafraid, and of the right voice. */
    int choose(const Marsh& m, Who who, bool splits) const
    {
        int best = who;
        float least = 1e9F;
        for (size_t i = who; i < m.bodies.size(); i += 6) {
            const glm::vec2 to = m.bodies[i].at - m.you.at;
            const float away = glm::length(to) + 0.01F;
            float cost = std::abs(away - 3.2F) + 9.0F * m.bodies[i].alarm;
            cost += 2.5F * (1.0F - glm::dot(to / away, m.you.ahead()));
            cost += splits ? 5.0F * (1.0F - m.bodies[i].flaw) : 0.0F;
            if (cost < least) {
                least = cost;
                best = i;
            }
        }
        return best;
    }

    /** @brief Once a frame: who plays next, and which fingers go down. */
    void conduct(Marsh& m, float dt)
    {
        wait += dt;
        // Your steps break it off. A phrase hardly begun is begun again.
        if (m.you.pace > 0.15F) {
            const auto& last = written[(next + written.size() - 1) % written.size()];
            const auto& horn = horns[last.who];
            if (horn.plays && 2 * horn.at < horn.line.size() + 1 && horn.since < 0.5F) {
                next = (next + written.size() - 1) % written.size();
            }
            for (auto& h : horns) {
                h.hush = h.plays && glm::distance(m.bodies[h.body].at, m.you.at) < 9.0F;
            }
            wait = 99.0F; // once you are still, somebody has been waiting to speak
        }
        const bool may = m.you.still > 2.6F;
        const Entry& entry = written[next];
        auto& horn = horns[entry.who];
        if (may && wait > entry.after && !horn.plays) {
            wait = 0.0F;
            horn.body = choose(m, entry.who, entry.what[0].how == Split);
            horn.take(entry.what, centre * std::exp2(entry.moved / 12.0F));
            next = (next + 1) % written.size();
            if (next == 0) { // the next time through it stands somewhere else
                centre *= std::exp2((centre > marsh.centre ? -4.9F : 3.2F) / 12.0F);
            }
        }

        std::vector<float> lit(m.bodies.size());
        for (auto& h : horns) {
            h.prepare();
            if (h.body >= 0) {
                lit[h.body] = std::max<float>(lit[h.body], h.loud);
                place(h, m);
            }
        }
        for (size_t i = 0; i < m.bodies.size(); ++i) {
            auto& b = m.bodies[i];
            const float to = std::max(lit[i], 0.09F * b.sings);
            b.glow += (to > b.glow ? 0.8F : 0.32F) * (to - b.glow);
        }
        warm = 0.6F * m.temper + 0.4F * m.closed;
    }

    /** @brief Where a horn is, for each ear. Far away it is duller, and never lost. */
    static void place(Horn& h, const Marsh& m)
    {
        const glm::vec2 to = m.bodies[h.body].at - m.you.at;
        const float away = glm::length(to) + 0.001F;
        const float side = glm::dot(to / away, glm::vec2(m.you.ahead().y, -m.you.ahead().x));
        const float far = std::max(1.5F / (0.5F + 0.16F * away * away), 0.6F);
        h.ear[0] = far * std::sqrt(0.5F * (1.0F - 0.85F * side));
        h.ear[1] = far * std::sqrt(0.5F * (1.0F + 0.85F * side));
        h.clear = std::clamp(1.76F / (1.0F + 0.16F * away), 0.18F, 1.0F);
    }

    /** @brief A block of sound, in short pieces so that the breath can move. */
    void play(size_t samples)
    {
        heard = {};
        while (heard[0].size() < samples) {
            const size_t piece = std::min<size_t>(256, samples - heard[0].size());
            std::vector<double> send(piece);
            std::array ears { send, send };
            for (auto& h : horns) {
                const auto part = h.sound(piece);
                for (size_t n = 0; n < piece; ++n) {
                    send[n] += 0.16 * part[n];
                    for (int e = 0; e < 2; ++e) {
                        h.gain[e] += 0.0004 * (h.ear[e] - h.gain[e]);
                        h.dull[e] += h.clear * (part[n] * h.gain[e] - h.dull[e]);
                        ears[e][n] += h.dull[e];
                    }
                }
            }
            rumble.pass(ears, send, warm);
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
    all.push_back({ m.you.at, m.you.face, m.you.pace });
    all.push_back({ m.temper, m.seconds, m.closed, m.bodies.size() });
    for (int i = 0; i < 6; ++i) {
        const Horn& h = band.horns[i];
        for (int k = 0; k < 12; k += 4) {
            auto& four = all.emplace_back();
            for (int j = 0; j < 4; ++j) {
                four[j] = h.air[k + j];
            }
        }
    }
    for (int i = 0; i < 6; ++i) {
        // A flawed body has the bulge and the dent of the pipe it plays.
        const auto& bore = band.horns[i].bore;
        all.push_back(bore ? glm::vec4(bore->bulge / bore->base, bore->where,
                                 bore->dent / bore->base, bore->there)
                           : glm::vec4(1.0F, 0.6F, 0.3F, 0.3F));
    }
    for (size_t i = 0; i < m.bodies.size(); ++i) {
        const Body& b = m.bodies[i];
        all.push_back({ b.at, b.glow, b.high });
        const bool plays = band.horns[i % 6].body == int(i);
        all.push_back({ b.speed, b.flaw, i % 6 + (plays ? 0.5F : 0.0F) });
    }
    return all;
}

void compose()
{
    auto window = create_window({ .title = "The whole marsh", .width = 2560, .height = 1440 });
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

    // Everyone senses everyone near, and you, on the clock of the picture.
    auto fabric = store(create_fabric("marsh"));
    // You are a presence: how near they all are, added up, is how closed in you are.
    auto you = make_persistent_shared<Nexus::Presence>(6.0F,
        [&m](const Nexus::PerceptionContext&) {
            const float dt = 1.0F / 60.0F;
            m.seconds += dt;
            m.you.walk(dt);
            m.temper += dt * 0.17F * std::min(1.0F, m.you.pace) * (1.0F - m.temper);
            m.temper -= dt * marsh.forgets * m.temper;
            m.closed += 0.8F * dt * (std::min(1.0F, 0.2F * m.round) - m.closed);
            m.round = 0.0F;
        },
        [](const Nexus::InfluenceContext&) { },
        [&m](uint32_t id, float weight) { m.round += m.known.contains(id) ? weight : 0.0F; });
    you->set_falloff([](float away) { return std::exp(-6.0F * away * away); });
    fabric->wire(you).position_from([&m] { return glm::vec3(m.you.at, 0.0F); }).finalise();

    for (size_t i = 0; i < m.bodies.size(); ++i) {
        auto body = make_persistent_shared<Nexus::Agent>(marsh.near,
            [&m, i](const Nexus::PerceptionContext& ctx) {
                m.live(m.bodies[i], ctx.spatial_results, 1.0F / 60.0F);
            },
            [](const Nexus::InfluenceContext&) { });
        fabric->wire(body)
            .position_from([&m, i] { return glm::vec3(m.bodies[i].at, 0.0F); })
            .finalise();
        m.known[body->id()] = i;
    }
    fabric->commit_every(1.0 / 60.0, Vruta::ProcessingToken::FRAME_ACCURATE);

    auto& tells = make_persistent(told(m, band));
    schedule_metro(1.0 / 60.0, [&m, &band, &tells] {
        band.conduct(m, 1.0F / 60.0F);
        tells = told(m, band);
    }, "conduct", Vruta::ProcessingToken::FRAME_ACCURATE);

    const auto view = [&m, window] {
        const glm::vec3 eye(m.you.at.x, marsh.tall, -m.you.at.y);
        const glm::vec3 ahead(m.you.ahead().x, -0.17F, -m.you.ahead().y);
        return Kinesis::look_at_perspective(
            eye, eye + ahead, glm::radians(58.0F), aspect_ratio(window), 0.05F, 80.0F);
    };
    const auto show = [&tells, view](const auto& drawn) {
        const auto renderer = drawn->get_render_processor();
        renderer->set_view_transform_source(view);
        renderer->set_cull_mode(Portal::Graphics::CullMode::NONE); // the view sets it too, so last
        renderer->add_binding("marsh", { 1, 0 });
        renderer->feed("marsh", [&tells] { return Kakshya::DataVariant(tells); });
    };

    show(vega.mint(StructureConfig::Object {
        .mesh = Kinesis::generate_grid(glm::vec3(0.0F), 80.0F, 80.0F, 2, 2),
        .render = { .target_window = window,
            .vertex_shader = "ground.vert",
            .fragment_shader = "ground.frag" },
    }));

    // One round body, drawn as many times as there are bodies. The shader makes each its own.
    const auto round = [](float t) {
        return glm::vec2(std::sin(glm::pi<float>() * t), std::cos(glm::pi<float>() * t));
    };
    auto singers = vega.mint(StructureConfig::Instances {
        .prototype_mesh = Kinesis::generate_revolution(round, 48, 64),
        .transforms = std::vector(m.bodies.size(), glm::mat4(1.0F)),
        .render = { .target_window = window,
            .vertex_shader = "body.vert",
            .fragment_shader = "body.frag" },
    });
    singers->get_network()->get_slot(0).dirty = true; // send them again, now that it draws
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
            .vertex_shader = "reed.vert",
            .fragment_shader = "reed.frag" },
    });
    reeds->get_network()->get_slot(0).dirty = true;
    show(reeds);

    auto sky = vega.mint(StructureConfig::Object {
        .mesh = Kinesis::generate_box(glm::vec3(0.0F), glm::vec3(38.0F)),
        .render = { .target_window = window,
            .vertex_shader = "ground.vert",
            .fragment_shader = "sky.frag" },
    });
    show(sky);

    // W, A, S and D walk. Drag to look round.
    const auto walks = [&m, window](IO::Keys key, glm::vec2 way) {
        on_key_pressed(window, key, [&m, way] { m.you.keys += way; });
        on_key_released(window, key, [&m, way] { m.you.keys -= way; });
    };
    walks(IO::Keys::W, { 1.0F, 0.0F });
    walks(IO::Keys::S, { -1.0F, 0.0F });
    walks(IO::Keys::D, { 0.0F, 1.0F });
    walks(IO::Keys::A, { 0.0F, -1.0F });

    auto& held = make_persistent(0.0);
    on_mouse_drag(window, IO::MouseButtons::Left,
        [&m, &held](double x, double) {
            m.you.turns += 0.0022F * (x - held);
            held = x;
        },
        [&held](double x, double) { held = x; });
}
