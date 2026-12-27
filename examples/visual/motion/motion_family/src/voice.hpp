#pragma once

#include "form.hpp"

/**
 * @file voice.hpp
 * @brief Who the family are and how they sound: the letters of a word, the state each body keeps,
 * and each voice's harmonics, swell, echo and place between the speakers.
 */

namespace {

using Symbol = RewriteOperator::Symbol;

/**
 * A symbol's numbers: which degree of the scale, how long a segment,
 * how it bends, how long it lasts.
 */
enum Letter : size_t {
    Degree,
    Length,
    Bend,
    Duration
};

/**
 * What makes one voice unlike another: its octave, which note of the scale it rests on, its speed,
 * the weight of each harmonic, how it swells and dies, how long it echoes and how it flutters.
 */
struct Voice {
    double octave { 1.0 };
    size_t mode {};
    float pace { 1.0F };
    std::vector<double> partials;
    double attack { 0.006 }, release { 0.03 };
    float echo { 0.45F };
    double flutter {}, depth {};
};

/**
 * Weights for a sine's harmonics: every stride-th from the first, each a share of the one before,
 * adding to one.
 */
std::vector<double> spectrum(size_t count, size_t stride, double share)
{
    const auto falling = Kinesis::Discrete::geometric_weights(count, share, true);
    std::vector<double> partials(2 + (count - 1) * stride, 0.0);
    for (size_t k = 0; k < count; ++k) {
        partials[1 + k * stride] = falling[k];
    }
    return partials;
}

/**
 * The same five notes for all, so none clash: each voice rests elsewhere in them
 * and sounds its own way.
 */
const std::array<Voice, limb.most> voices { {
    { 1.0, 0, 1.0F, spectrum(2, 2, 0.11), 0.006, 0.03, 0.45F, 0.0, 0.0 },
    { 2.0, 0, 1.0F, spectrum(2, 3, 0.54), 0.002, 0.12, 0.6F, 0.0, 0.0 },
    { 1.0, 4, 0.7F, spectrum(3, 2, 0.42), 0.08, 0.2, 0.35F, 5.5, 0.35 },
    { 0.5, 2, 1.4F, spectrum(3, 1, 0.52), 0.004, 0.05, 0.25F, 11.0, 0.65 },
    { 2.0, 3, 0.55F, spectrum(3, 1, 0.18), 0.25, 0.6, 0.65F, 0.7, 0.45 },
} };

/** Five pure fifths stacked and folded into one octave: the whole scale. */
std::vector<double> five_notes()
{
    auto notes = Kinesis::Discrete::power_series(5, 1.5, 1.0, 1.0 / 1.5);
    for (double& ratio : notes) {
        ratio = std::exp2(Kinesis::wrap(std::log2(ratio), 0.0, 1.0));
    }
    std::ranges::sort(notes);
    return notes;
}

/** How far a degree of the scale lies above its first note, as a ratio. */
double rung(size_t degree)
{
    static const auto notes = five_notes();
    return notes[degree % notes.size()] * std::exp2(degree / notes.size());
}

/** How many degrees a word writes with: two octaves. */
constexpr size_t degrees = 10;

/** The frequency of a degree of the scale, counted from the note a voice rests on. */
double pitch_of(double degree, const Voice& voice)
{
    constexpr double root = 220.0;
    const size_t step = degree + voice.mode;
    return voice.octave * root * rung(step);
}

/**
 * Two degrees sit well together when the steps between their notes are a
 * unison, third, fourth or fifth.
 */
bool consonant(double a, double b)
{
    const auto semitones
        = [](size_t degree) { return std::lround(12.0 * std::log2(rung(degree))); };
    const auto apart = std::abs(semitones(a) - semitones(b)) % 12;
    return apart == 0 || (apart >= 3 && apart <= 5) || apart == 7;
}

/** A hold on one's own time: playing or growing, held, and how fast. */
struct Tempo {
    std::atomic<bool> moving {}, held {};
    std::atomic<float> pace { 1.0F };
};

/** One body: its word, its two times, its voice and what it has heard. */
struct Body {
    std::shared_ptr<RewriteOperator> word;
    std::shared_ptr<Sine> tone;
    std::shared_ptr<FeedbackBuffer> ring;
    std::shared_ptr<FeedbackProcessor> echo;
    std::shared_ptr<Kriya::Course> age, moment;
    Tempo tempo;
    Voice voice;
    std::shared_ptr<Nexus::Presence> agent;

    std::shared_ptr<Nexus::Hull> hull;

    std::atomic<bool> live {}, open {}, silenced {};
    std::atomic<float> degree {};

    std::vector<double> heard;
    uint64_t written {};
    float unfolding {}, loudness {}, jolt {};
    glm::vec3 place {};

    /**
     * Where the one it attends to lies, and how much it leans to it:
     * above zero drawn, below repelled.
     */
    glm::vec3 toward { 1.0F, 0.0F, 0.0F };
    float bond {}, wanted {};
    float rally {};

    /**
     * The voice: the letter it is on, how far into it,
     * how fast it reads and where it is asked to start.
     */
    std::atomic<uint32_t> voiced {};
    std::atomic<int> cue { -1 };
    std::atomic<float> rate {};
    double into {};

    /** How much of its sound reaches each speaker. */
    std::atomic<float> left {}, right {};

    /**
     * Whether the middle one has called it in, whether it is up against it,
     * and how far it leans to get there.
     */
    bool called {}, going {};
    std::atomic<bool> visiting {};
    float come {};

    /** What one commit's neighbours add up to: whether it gives way, and the nearest's weight. */
    bool yields {};
    float nearest {};
};

struct Family {
    std::array<Body, limb.most> bodies;
    Centre centre;
    Tempo middle;
    std::atomic<size_t> focus {};
    Kinesis::Stochastic::Stochastic chance { Kinesis::Stochastic::Algorithm::UNIFORM, 17 };
    Kriya::TimedAction outing { get_scheduler(), Vruta::ProcessingToken::FRAME_ACCURATE };
    Kriya::TimedAction nursing { get_scheduler(), Vruta::ProcessingToken::FRAME_ACCURATE };
    std::atomic<bool> back {}, birth {}, next {};

    /** The time the keys hold: a body's, or the middle one's past the last of them. */
    Tempo& tempo(size_t at) { return at == limb.most ? middle : bodies[at].tempo; }
};

/**
 * Reads a voice along its phrase by a span of its own time, either way, and returns how far into
 * its letter it is.
 */
float advance(Body& body, std::span<const Symbol> phrase, double step)
{
    const size_t count = phrase.size();
    const auto lasts
        = [phrase](size_t i) { return std::max(phrase[i].parameters[Duration], 0.01); };

    size_t at = body.voiced % count;
    body.into += step;
    while (body.into >= lasts(at)) {
        body.into -= lasts(at);
        at = (at + 1) % count;
    }
    while (body.into < 0.0) {
        at = (at + count - 1) % count;
        body.into += lasts(at);
    }
    body.voiced = at;
    return body.into / lasts(at);
}

/**
 * A body's voice: its tone behind a soft gate on the logic of the word,
 * and a ring that echoes.
 */
void give_voice(Body& body, size_t index, const std::shared_ptr<FeedbackBuffer>& parent)
{
    constexpr double level = 0.45;
    const double sample_time = 1.0 / Config::get_sample_rate();
    const uint32_t delay = 4800 + 1700 * index;

    body.tone = vega.Sine(220.0F, level);
    body.ring = vega.FeedbackBuffer(0, 512, 0.45F, delay) | Audio[0];
    body.ring->set_default_processor(std::make_shared<NodeSourceProcessor>(body.tone, 1.0F, true));

    attach_quick_process(
        [&body, sample_time, held = 0.0, turn = 0.0](
            const std::shared_ptr<AudioBuffer>& buffer) mutable {
            const Voice& voice = body.voice;
            const double to = body.open ? 1.0 : 0.0;
            for (double& sample : buffer->get_data()) {
                held = Kinesis::damp_asymmetric(held, to, voice.attack, voice.release, sample_time);
                turn = Kinesis::wrap(turn + voice.flutter * sample_time, 0.0, 1.0);
                const double wave = std::sin(glm::two_pi<double>() * turn);
                const double shaken = 1.0 - voice.depth * (0.5 + 0.5 * wave);
                const double sung = sample / level;
                sample = level * held * shaken
                    * Kinesis::Discrete::chebyshev_series({ &sung, 1 }, voice.partials);
            }
        },
        body.ring);

    body.echo = create_processor<FeedbackProcessor>(body.ring, body.voice.echo, delay);
    if (parent) {
        body.echo->set_lag_source(parent);
    }
}

/** Puts each voice on the side its body is seen, by weights read at every block. */
void place_voices(Family& family)
{
    for (Body& body : family.bodies) {
        const ChannelWeights placed {
            { 0, Kinesis::TimeMap { .fn = [&body](double) { return body.left.load(); } } },
            { 1, Kinesis::TimeMap { .fn = [&body](double) { return body.right.load(); } } }
        };
        route_buffer(body.ring, placed, std::numeric_limits<double>::infinity());
    }
}

/** One block of one voice: reads its word on by the block and sounds the letter it reaches. */
void sing(Body& body, RelationSlot& slot, double block)
{
    const auto phrase = body.word->active_symbols();
    if (!body.live || phrase.empty()) {
        body.open = false;
        return;
    }
    if (const int cue = body.cue.exchange(-1); cue >= 0) {
        body.voiced = cue;
        body.into = 0.0;
    }
    const float into = advance(body, phrase, block * body.rate);
    const auto& letter = phrase[body.voiced].parameters;
    const float open_for = 0.75F - 1.2F * std::abs(letter[Bend]);
    body.open = into < open_for && !body.silenced;
    body.degree = letter[Degree];
    if (body.open) {
        body.tone->set_frequency(pitch_of(letter[Degree], body.voice));
    }
    slot.level = letter[Degree];
}

/** Shares a body's voice between the speakers by where it is seen, at equal power. */
void pan(Body& body, const glm::mat4& look)
{
    constexpr float wide = 0.35F;
    const glm::vec4 seen = look * glm::vec4(body.place, 1.0F);
    const float side = std::clamp(std::atan2(seen.x, -seen.z) / wide, -1.0F, 1.0F);
    std::array<double, 2> share {};
    Kinesis::cyclic_weights(0.25 * (side + 1.0F), share);
    body.left = body.live ? share[0] : 0.0;
    body.right = body.live ? share[1] : 0.0;
}

}
