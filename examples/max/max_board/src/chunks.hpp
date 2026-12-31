#pragma once

#include "MayaFlux/MayaFlux.hpp"
#include "MayaFlux/WorkflowIncludes.hpp"

using namespace MayaFlux::Yantra;
using Sound = std::shared_ptr<Common::AudioSource>;
using Grain = Kakshya::RegionSegment;

/** What is heard in a chunk, and can be passed on. */
enum class Heard : uint8_t { LOUD, BRIGHT, HIGH, ROUGH, LONG };

/** What can be shaped in a chunk by something heard in another. */
enum class Shaped : uint8_t { LEVEL, SPEED, PLACE, SHARE };

constexpr std::array<const char*, 5> heard_names { "loud", "bright", "high", "rough", "long" };
constexpr std::array<const char*, 4> shaped_names { "level", "speed", "place", "part" };

using Values = std::array<double, heard_names.size()>; ///< Each from 0 to 1: its rank among all the chunks

/** How far each inlet reaches, from a value of 0 to a value of 1. */
constexpr struct {
    double quiet = 0.12;
    double loud = 1.1;
    double octaves = 3.0; ///< Speed, half of them down and half up
    double least = 0.12; ///< Share of a chunk that is played at the least
    double fade = 0.006; ///< Seconds
    double shortest = 0.3; ///< Seconds from one cut to the next, at the least
} reach;

/** One chunk of the sound and what was measured in it. */
struct Chunk {
    uint64_t from {};
    uint64_t length {};
    Values logs {}; ///< As measured, as natural logarithms
    Values values {};
    std::vector<float> shape; ///< Its peaks, for the picture
};

/** Every chunk, and each measure of all of them in order, to rank by. */
struct Chunks {
    std::shared_ptr<std::vector<Grain>> grains;
    std::vector<Chunk> all;
    std::array<std::vector<double>, heard_names.size()> ordered;
};

/** What a chunk was told to do this time. */
struct Shape {
    double level { 1.0 };
    double speed { 1.0 };
    double place { 0.5 };
    double share { 1.0 };
};

/** @brief Where a measured value stands among all the chunks, between two of them when it is between. */
inline double rank_of(const Chunks& chunks, size_t which, double log)
{
    const auto& ordered = chunks.ordered[which];
    const size_t next = std::ranges::lower_bound(ordered, log) - ordered.begin();
    if (next == 0 || next >= ordered.size()) {
        return next ? 1.0 : 0.0;
    }
    const double gap = ordered[next] - ordered[next - 1];
    const double into = gap > 0.0 ? (log - ordered[next - 1]) / gap : 1.0;
    return (next - 1 + into) / (ordered.size() - 1);
}

/** @brief Put every measure in order, and give each chunk its ranks. */
inline void rank(Chunks& chunks)
{
    for (size_t which = 0; which < heard_names.size(); ++which) {
        auto& ordered = chunks.ordered[which];
        for (const Chunk& chunk : chunks.all) {
            ordered.push_back(chunk.logs[which]);
        }
        std::ranges::sort(ordered);
        for (Chunk& chunk : chunks.all) {
            chunk.values[which] = rank_of(chunks, which, chunk.logs[which]);
        }
    }
}

inline Chunk chunk_of(const Grain& grain, std::span<const double> samples)
{
    const uint64_t within = grain.offset_in_region.empty() ? 0 : grain.offset_in_region.front();
    Chunk chunk { .from = grain.source_region.start_coordinates.front() + within,
        .length = grain.segment_size.front() };
    constexpr size_t columns = 56;
    chunk.shape.resize(columns);
    for (size_t c = 0; c < columns; ++c) {
        const uint64_t low = chunk.from + chunk.length * c / columns;
        const uint64_t high = std::min<uint64_t>(chunk.from + chunk.length * (c + 1) / columns, samples.size());
        for (uint64_t i = low; i < high; ++i) {
            chunk.shape[c] = std::max<float>(chunk.shape[c], std::abs(samples[i]));
        }
    }
    return chunk;
}

/** @brief Cut a sound where it is quietest, and measure every piece. */
inline Chunks cut_up(const std::shared_ptr<Kakshya::DynamicSoundStream>& stream)
{
    FeatureExtractorConfig quiet;
    quiet.method = ExtractionMethod::QUIET_PIECES;
    quiet.quiet_min_distance = reach.shortest * Config::get_sample_rate();

    std::vector<double> samples(stream->get_num_frames());
    stream->get_channel_frames(samples, 0, 0);

    // Every channel is cut at quiet places of its own, so one of them says where, and a chunk is of all of them
    const auto one = std::make_shared<Kakshya::DynamicSoundStream>(stream->get_sample_rate(), 1);
    one->write_frames(samples);
    Chunks out;
    out.grains = std::make_shared<std::vector<Grain>>(Granular::SegmentGrains(one).cut(quiet).found().data);
    for (Grain& grain : *out.grains) {
        grain.source_region.end_coordinates.back() = stream->get_num_channels() - 1;
    }

    std::vector<Kakshya::Region> regions;
    for (const Grain& grain : *out.grains) {
        out.all.push_back(chunk_of(grain, samples));
        const Chunk& chunk = out.all.back();
        regions.push_back(Kakshya::Region::audio_span(chunk.from, chunk.from + chunk.length - 1, 0, 0));
    }

    RegionSelectorConfig config;
    config.window_size = 2048;
    config.hop_size = 512;
    config.measures = {
        { .by = MeasuredBy::ENERGY, .energy = EnergyMethod::RMS },
        { .by = MeasuredBy::SPECTRAL, .spectral = SpectralMethod::CENTROID },
        { .by = MeasuredBy::WAVEFORM, .waveform = WaveformMethod::FREQUENCY },
        { .by = MeasuredBy::WAVEFORM, .waveform = WaveformMethod::HARMONICITY },
    };
    const auto measured = measure_regions(regions, stream, config);

    for (size_t which = 0; which < heard_names.size(); ++which) {
        for (size_t i = 0; i < out.all.size(); ++i) {
            const double value = which < 4 ? measured(i, which) : 1.0 * out.all[i].length;
            const double log = std::log(std::isfinite(value) ? std::max(value, 1.0e-4) : 1.0e-4);
            const bool harmonic = Heard { static_cast<uint8_t>(which) } == Heard::ROUGH;
            out.all[i].logs[which] = harmonic ? -log : log;
        }
    }
    rank(out);
    return out;
}

/**
 * @brief What is heard in a chunk once it has been shaped.
 *
 * Twice the speed is twice every frequency and half the length, so these need no
 * second measurement. They are what the chunk passes on.
 */
inline Values as_sounded(const Chunks& chunks, const Chunk& chunk, const Shape& shape)
{
    Values out = chunk.values;
    const auto move = [&](Heard which, double by) {
        const size_t i = std::to_underlying(which);
        out[i] = rank_of(chunks, i, chunk.logs[i] + by);
    };
    move(Heard::LOUD, std::log(shape.level));
    move(Heard::BRIGHT, std::log(shape.speed));
    move(Heard::HIGH, std::log(shape.speed));
    move(Heard::LONG, std::log(shape.share / shape.speed));
    return out;
}
