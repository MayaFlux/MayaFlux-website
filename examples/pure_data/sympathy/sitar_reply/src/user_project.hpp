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

/** @brief A string: what it did one swing ago, a little softer, again and again. */
struct String {
    std::shared_ptr<Buffers::AudioBuffer> sound;
    double swing; ///< Samples in one swing
    double left = 0.0; ///< How much of a pluck is still to come
    std::vector<double> bridge = Kinesis::Discrete::hysteresis_gate_state(0.008, 0.02);
    double touched = 0.0, heard = 0.0;

    String(double hz, double seconds, uint32_t ear, std::shared_ptr<Buffers::AudioBuffer> other)
        : sound(vega.AudioBuffer() | Audio[ear])
        , swing(48000.0 / hz)
    {
        // One bit for each sample: is the other louder than I am, just now?
        create_processor<Buffers::LogicProcessor>(sound, std::make_shared<Nodes::Generator::Logic>(
            Kinesis::Discrete::comparator, 2, Kinesis::Discrete::comparator_state(0.03)))
            ->add_key(other);

        const double keep = std::pow(10.0, -3.0 / (hz * seconds));
        auto again = [this, keep](double hears, std::span<const double> past, std::span<double>) {
            return touch(pulled() + answer(hears) + keep * (0.97 * past[0] + 0.03 * past[1]));
        };
        const std::vector ago { swing, swing + 1.0 };
        create_processor<Buffers::FeedbackProcessor>(sound, again, ago)->set_interpolation(3);
    }

    /** @brief A small click each time that bit turns over. */
    double answer(double hears)
    {
        const double click = 0.006 * (hears - heard);
        heard = hears;
        return click;
    }

    void pluck() { left = 1.0; }

    /** @brief The shape a finger pulls it into, close to one end, and lets go. */
    double pulled()
    {
        if (left <= 0.0) {
            return 0.0;
        }
        left -= 1.0 / swing;
        return 0.4 * (std::min(left / 0.89, (1.0 - left) / 0.11) - 0.5);
    }

    /** @brief It clicks when it meets the bridge, and again when it leaves. */
    double touch(double here)
    {
        const double touches = Kinesis::Discrete::hysteresis_gate(here, bridge);
        const double click = 0.02 * (touches - touched);
        touched = touches;
        return here - click;
    }
};

void compose()
{
    set_mix_normalization_for_channels({ 0, 1 }, false); // added up, not shared out

    auto& shehnai = make_persistent<Shehnai>();
    std::vector<String*> strings;
    for (const double ratio : { 0.5, 0.75, 1.0, 1.125, 1.2, 1.333,
             1.5, 1.667, 1.8, 2.0, 2.25, 2.4 }) {
        const uint32_t ear = strings.size() % 2;
        strings.push_back(&make_persistent<String>(293.7 * ratio, 4.0, ear, shehnai.sound));
    }

    const std::vector<Note> phrase { { 1.0, 0.53, 2.6 }, { 1.2, 0.54, 0.5 }, { 1.125, 0.54, 0.4 },
        { 1.0, 0.52, 1.7 }, { 1.0, 0.0, 2.8 }, { 1.333, 0.54, 0.7 }, { 1.5, 0.56, 2.7 },
        { 1.8, 0.56, 0.35 }, { 1.667, 0.56, 0.35 }, { 1.5, 0.54, 1.9 }, { 1.5, 0.0, 5.0 } };

    schedule_pattern(Kriya::recurring(phrase),
        [&shehnai](const Note& note) { shehnai.play(note); }, lengths(phrase), "phrase");
    schedule_metro(0.01, [&shehnai] { shehnai.breathe(); }, "breath");
    schedule_metro(1.0 / 60.0, [&shehnai] { shehnai.slide(); }, "fingers",
        Vruta::ProcessingToken::FRAME_ACCURATE);
    // The sitar is the same strings, plucked while the shehnai takes a breath.
    schedule_pattern(Kriya::recurring(std::vector<size_t> { 2, 4, 3, 0, 6, 5, 3, 1, 2, 0 }),
        [strings](size_t which) { strings[which]->pluck(); },
        { 5.9, 0.35, 0.35, 1.0, 6.6, 0.5, 0.35, 0.35, 0.9, 2.7 }, "sitar");
    schedule_metro(0.01, [&shehnai, strings] {
        double ringing = 0.0;
        for (const auto* string : strings) {
            ringing += Kinesis::Discrete::rms(string->sound->get_data(), 1, 512, 512)[0];
        }
        shehnai.press(ringing);
    }, "press");
}
