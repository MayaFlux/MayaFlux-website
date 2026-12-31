#include "MayaFlux/MayaFlux.hpp"

#include "MayaFlux/Kinesis/Discrete/Analysis.hpp"

void settings()
{
}

/** @brief Where to go from the first note, how hard to blow, and for how long. */
struct Note {
    double ratio, breath, seconds;
};

/** @brief A reed on a cone. The fingers slide, and never jump. */
struct Shehnai {
    std::shared_ptr<Nodes::Network::DuctNetwork> pipe;
    std::shared_ptr<Buffers::AudioBuffer> sound; ///< What the strings hear of it
    std::atomic<double> toward { 293.7 }, bend { 1.0 };
    double pitch = 293.7, breath = 0.0, since = 0.0;
    double slack = 1.0, drift = 0.0; ///< Lips not closed yet, and never quite still
    double pressed = 0.0; ///< How far the strings have pushed the reed shut

    /** @brief How long this cone has to be for a pitch, measured. */
    double length(double hz) { return 153.25 / hz - 0.0591 - 1711.0 / (hz * hz); }

    Shehnai()
    {
        pipe = vega.DuctNetwork(length(pitch), std::vector { 0.004, 0.0062, 0.0095, 0.016 })
            | Audio[{ 0, 1 }];
        pipe->set({ .scale = 0.2, .pressure = 0.0, .smoothing = 0.02, .resonance = 2900.0,
            .reed_damping = 8000.0, .noise_cutoff = 5000.0, .reed_area = 1.46e-4,
            .closing_pressure = 2600.0 });

        pipe->set_output_mode(Nodes::Network::OutputMode::AUDIO_COMPUTE);
        sound = vega.NetworkAudioBuffer(0, 512, pipe) | Audio[0];
        auto right = vega.AudioBuffer() | Audio[1];
        attach_quick_process([this](const std::shared_ptr<Buffers::AudioBuffer>& buffer) {
            buffer->get_data() = sound->get_data();
        }, right);
    }

    void play(const Note& note)
    {
        slack = breath > 0.0 ? 0.25 : 1.0; // after a silence the lips have to find it again
        since = 0.0;
        breath = note.breath;
        toward = 293.7 * note.ratio;
    }

    /** @brief A hundred times a second: windy and a little flat at first, then the lips close. */
    void breathe()
    {
        since += 0.01;
        slack *= 0.88;
        drift += 0.06 * (get_uniform_random(-1.0, 1.0) - drift);
        const double shake = std::clamp(since - 0.5, 0.0, 1.0) * std::sin(33.0 * since);

        bend = 1.0 - 0.035 * slack + 0.03 * drift + 0.004 * shake;
        const double lip = 0.3 * (1.0 - slack) + 0.4 * drift + 0.08 * shake + pressed;
        const double push = breath * (1.0 + 0.25 * drift + 0.03 * shake) * (1.0 - 0.5 * pressed);
        pipe->set({ .pressure = 2600.0 * push, .noise = 0.09 + 0.35 * slack,
            .lip = std::clamp(lip, 0.0, 1.0) });
    }

    /** @brief The louder they ring, the less of the breath gets in. */
    void press(double ringing) { pressed += 0.05 * (std::min(0.9, 2.0 * ringing) - pressed); }

    void slide()
    {
        pitch += 0.13 * (toward - pitch);
        (void)pipe->set_length(length(pitch * bend));
    }
};

/** @brief The seconds of each note, for the pattern. */
std::vector<double> lengths(const std::vector<Note>& phrase)
{
    const auto each = phrase | std::views::transform(&Note::seconds);
    return { each.begin(), each.end() };
}

void compose()
{
    set_mix_normalization_for_channels({ 0, 1 }, false); // added up, not shared out

    auto& shehnai = make_persistent<Shehnai>();
    // Twelve strings, and the first four sounds in each.
    std::vector<double> pitches, narrow;
    for (const double ratio : { 0.5, 0.75, 1.0, 1.125, 1.2, 1.333,
             1.5, 1.667, 1.8, 2.0, 2.25, 2.4 }) {
        for (const double sound : { 1.0, 2.0, 3.0, 4.0 }) {
            pitches.push_back(293.7 * ratio * sound);
            narrow.push_back(0.45 * pitches.back() * 3.5 / sound); // rings for 3.5 seconds, or less
        }
    }
    auto strings = vega.ResonatorNetwork(pitches, narrow) | Audio[{ 0, 1 }];
    strings->set_output_scale(2.5);

    auto hears = [&shehnai, at = size_t { 0 }](double) mutable {
        return shehnai.sound->get_data()[at++ % 512];
    };
    for (size_t i = 0; i < pitches.size(); ++i) {
        strings->set_resonator_exciter(i, vega.Polynomial(hears));
    }

    const std::vector<Note> phrase { { 1.0, 0.53, 2.6 }, { 1.2, 0.54, 0.5 }, { 1.125, 0.54, 0.4 },
        { 1.0, 0.52, 1.7 }, { 1.0, 0.0, 2.8 }, { 1.333, 0.54, 0.7 }, { 1.5, 0.56, 2.7 },
        { 1.8, 0.56, 0.35 }, { 1.667, 0.56, 0.35 }, { 1.5, 0.54, 1.9 }, { 1.5, 0.0, 5.0 } };

    schedule_pattern(Kriya::recurring(phrase),
        [&shehnai](const Note& note) { shehnai.play(note); }, lengths(phrase), "phrase");
    schedule_metro(0.01, [&shehnai] { shehnai.breathe(); }, "breath");
    schedule_metro(1.0 / 60.0, [&shehnai] { shehnai.slide(); }, "fingers",
        Vruta::ProcessingToken::FRAME_ACCURATE);
    schedule_metro(0.01, [&shehnai, strings] {
        const auto rings = strings->get_audio_buffer().value_or(std::vector<double> { 0.0 });
        const double ringing = Kinesis::Discrete::rms(rings, 1, rings.size(), rings.size())[0];
        shehnai.press(ringing);
    }, "press");
}
