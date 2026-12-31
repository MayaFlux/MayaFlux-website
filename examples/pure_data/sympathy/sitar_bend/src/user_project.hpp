#include "MayaFlux/MayaFlux.hpp"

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
    std::atomic<double> toward { 293.7 }, bend { 1.0 };
    double pitch = 293.7, breath = 0.0, since = 0.0;
    double slack = 1.0, drift = 0.0; ///< Lips not closed yet, and never quite still

    /** @brief How long this cone has to be for a pitch, measured. */
    double length(double hz) { return 153.25 / hz - 0.0591 - 1711.0 / (hz * hz); }

    Shehnai()
    {
        pipe = vega.DuctNetwork(length(pitch), std::vector { 0.004, 0.0062, 0.0095, 0.016 })
            | Audio[{ 0, 1 }];
        pipe->set({ .scale = 0.2, .pressure = 0.0, .smoothing = 0.02, .resonance = 2900.0,
            .reed_damping = 8000.0, .noise_cutoff = 5000.0, .reed_area = 1.46e-4,
            .closing_pressure = 2600.0 });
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
        const double lip = 0.3 * (1.0 - slack) + 0.4 * drift + 0.08 * shake;
        const double push = breath * (1.0 + 0.25 * drift + 0.03 * shake);
        pipe->set({ .pressure = 2600.0 * push, .noise = 0.09 + 0.35 * slack,
            .lip = std::clamp(lip, 0.0, 1.0) });
    }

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
    auto& shehnai = make_persistent<Shehnai>();
    const std::vector<Note> phrase { { 1.0, 0.53, 2.6 }, { 1.2, 0.54, 0.5 }, { 1.125, 0.54, 0.4 },
        { 1.0, 0.52, 1.7 }, { 1.0, 0.0, 2.8 }, { 1.333, 0.54, 0.7 }, { 1.5, 0.56, 2.7 },
        { 1.8, 0.56, 0.35 }, { 1.667, 0.56, 0.35 }, { 1.5, 0.54, 1.9 }, { 1.5, 0.0, 5.0 } };

    schedule_pattern(Kriya::recurring(phrase),
        [&shehnai](const Note& note) { shehnai.play(note); }, lengths(phrase), "phrase");
    schedule_metro(0.01, [&shehnai] { shehnai.breathe(); }, "breath");
    schedule_metro(1.0 / 60.0, [&shehnai] { shehnai.slide(); }, "fingers",
        Vruta::ProcessingToken::FRAME_ACCURATE);
}
