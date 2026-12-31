#pragma once

#include "MayaFlux/MayaFlux.hpp"

/** A note of the horn: semitones above its centre, seconds, how hard it is blown, and whether the lips slide into it. */
struct Blown {
    float high {};
    float seconds {};
    float push {}; ///< Nothing is a rest
    bool slides {};
};

/** What it plays: a few leaps, said again higher, hurried, and at last held. */
inline const std::vector<Blown> tune {
    { 0.0F, 0.62F, 0.45F }, { 3.2F, 0.31F, 0.5F }, { 10.1F, 0.34F, 0.62F }, { 8.0F, 0.95F, 0.6F, true }, { 0.0F, 0.4F, 0.0F },
    { 5.1F, 0.32F, 0.5F }, { 6.9F, 0.32F, 0.55F }, { 12.2F, 0.4F, 0.9F }, { 1.0F, 1.55F, 0.5F, true }, { 0.0F, 0.5F, 0.0F },
    { 1.0F, 0.32F, 0.4F }, { 0.0F, 1.7F, 0.75F, true }, { 0.0F, 0.4F, 0.0F },
    { 15.4F, 0.36F, 1.0F }, { 13.3F, 0.34F, 0.8F }, { 6.4F, 0.62F, 0.4F }, { 13.3F, 0.3F, 0.7F }, { 11.2F, 1.1F, 0.95F, true }, { 0.0F, 0.45F, 0.0F },
    { 18.6F, 0.3F, 1.0F }, { 12.2F, 0.3F, 0.6F }, { 8.0F, 0.3F, 0.45F }, { 3.2F, 0.3F, 0.35F }, { 1.0F, 0.9F, 0.25F, true }, { 0.0F, 0.4F, 0.0F },
    { 5.1F, 0.5F, 0.8F }, { 8.0F, 0.5F, 0.9F }, { 0.0F, 2.2F, 0.55F, true }, { 0.0F, 0.4F, 0.0F },
};

/**
 * @brief Blow the tune on a horn and keep what is heard as a recording.
 *
 * Nothing here was ever recorded. A reed is blown at one end of a widening pipe,
 * and the pipe is asked for its sound a few milliseconds at a time. Two pipes take
 * turns, so that one can be fingered while the other sounds.
 */
inline std::shared_ptr<Kakshya::DynamicSoundStream> blow_horn()
{
    constexpr double blown = 2600.0; // the breath that would press the reed shut
    constexpr double centre = 146.0; // hertz
    constexpr uint32_t block = 256;
    const uint32_t rate = Config::get_sample_rate();

    std::array<std::shared_ptr<Nodes::Network::DuctNetwork>, 2> pipes;
    for (auto& pipe : pipes) {
        pipe = vega.DuctNetwork(0.98, std::vector { 0.0072, 0.0078, 0.012, 0.022 });
        pipe->set({ .scale = 0.3, .pressure = 0.0, .noise = 0.002, .noise_cutoff = 1500.0, .reed_area = 1.46e-4, .closing_pressure = blown });
    }
    // The length a note needs is a little less than half its wave
    const auto finger = [&](size_t which) {
        const double hz = centre * std::exp2(tune[which].high / 12.0);
        pipes[which % 2]->set_length(137.886 / hz - 0.03976 - 402.0 / (hz * hz));
    };

    std::vector<double> heard;
    finger(0);
    for (size_t which = 0; which < tune.size(); ++which) {
        const Blown& note = tune[which];
        bool fingered = which + 1 == tune.size();
        for (float t = 0.0F; t < note.seconds; t += static_cast<float>(block) / rate) {
            if (!fingered && t > 0.1F) { // the other one has died away by now
                finger(which + 1);
                fingered = true;
            }
            // The breath swells and leaves, and late in a note it shakes
            const float swell = std::sin(glm::pi<float>() * std::pow(t / note.seconds, 0.62F));
            const float shake = Kinesis::map_clamped(t, 0.28F, 0.78F, 0.0F, 0.03F) * std::sin(31.0F * t);
            const float push = 0.37F + 0.29F * note.push * (0.45F + 0.55F * swell);
            const float lip = note.slides ? Kinesis::map_clamped(t, 0.0F, 0.45F, 0.55F, 0.12F) : 0.12F;
            for (size_t i = 0; i < pipes.size(); ++i) {
                const bool on = note.push > 0.0F && i == which % 2;
                pipes[i]->set({ .pressure = on ? blown * push * (1.0F + shake) : 0.0,
                    .smoothing = on ? 0.02 : 0.03,
                    .resonance = 2300.0 + 500.0 * lip,
                    .reed_damping = 9000.0,
                    .lip = std::clamp(lip + 2.0F * shake, 0.0F, 1.0F) });
                pipes[i]->process_batch(block);
            }
            const auto one = *pipes[0]->get_audio_buffer();
            const auto other = *pipes[1]->get_audio_buffer();
            std::ranges::transform(one, other, std::back_inserter(heard), std::plus {});
        }
    }
    auto recording = std::make_shared<Kakshya::DynamicSoundStream>(rate, 1);
    recording->write_frames(heard);
    return recording;
}
