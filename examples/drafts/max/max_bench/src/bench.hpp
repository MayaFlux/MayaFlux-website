#pragma once

#include "finds.hpp"

/** A box in pixels, from the top left of the window. */
struct Box {
    glm::vec2 at {};
    glm::vec2 size {};

    [[nodiscard]] bool has(glm::vec2 point) const
    {
        return glm::all(glm::greaterThanEqual(point, at)) && glm::all(glm::lessThan(point, at + size));
    }
};

constexpr struct {
    glm::vec2 window { 1600, 900 };
    Box picture { { 20, 20 }, { 1024, 576 } };
    Box row { { 1064, 20 }, { 516, 700 } };
    Box strip { { 20, 616 }, { 1024, 84 } };
    Box marks { { 20, 704 }, { 1024, 116 } };
    float lane = 14.0F;
    float gap = 8.0F;
} place;

constexpr struct {
    glm::vec4 paper { 0.012F, 0.012F, 0.015F, 1.0F };
    glm::vec4 well { 0.004F, 0.004F, 0.005F, 1.0F };
    glm::vec4 line { 0.75F, 0.73F, 0.66F, 1.0F };
    glm::vec4 found { 0.10F, 0.32F, 0.28F, 1.0F };
    glm::vec4 drawn { 0.75F, 0.30F, 0.05F, 1.0F };
    glm::vec4 taken { 1.0F, 0.85F, 0.55F, 1.0F };
} ink;

/** One stretch of a sound that was made from others, and what the film showed there. */
struct Piece {
    uint64_t from {};
    uint64_t length {};
    double seconds {};
    Outline outline;
};

/** What the picture shows for one place in a sound. */
struct Seen {
    double seconds {};
    const Outline* outline { &whole_picture };
};

/** The film window and what it shares with Voiced: the sound, its position, its lists and what is taken. */
struct Bench {
    std::shared_ptr<Film> film;
    std::shared_ptr<Yantra::Voiced::VoicedWorkflow> voiced;
    Sound first; ///< The film's own sound
    std::map<Sound, std::vector<Piece>> made; ///< Sounds put together from finds
    uint32_t cuts {};
    Sound arriving; ///< Made, and being measured by Voiced

    std::vector<Find> row;
    std::optional<Find> carried; ///< Held by the hand, on its way to another place in the row
    glm::vec2 hand {};
    bool scrubbing {};

    std::vector<std::shared_ptr<Kriya::SamplingPipeline>> players;
    Sound played_from;
    std::optional<size_t> heard; ///< The place in the row that sounds
    uint32_t heard_for {};
    bool onward {}; ///< Play the next one when this is over

    std::vector<glm::vec2> line; ///< Being drawn on the picture, from 0 to 1
    uint64_t line_from {};
    std::optional<uint64_t> stretch_from; ///< Being pulled out on the strip
    uint32_t ticks {};

    [[nodiscard]] Sound sound() const
    {
        const auto active = voiced->active();
        return active && active->length > 0 ? active : first;
    }
};

/** @brief What the film shows where a sound is at a frame. */
inline Seen seen_at(const Bench& bench, const Sound& sound, uint64_t frame)
{
    const auto made = bench.made.find(sound);
    if (made == bench.made.end()) {
        return { .seconds = frame / sound->rate };
    }
    for (const Piece& piece : made->second) {
        if (frame < piece.from + piece.length) {
            return { piece.seconds + (frame - piece.from) / sound->rate, &piece.outline };
        }
    }
    return {};
}

/** @brief Where the sound is: playing, or where it was left. */
inline uint64_t frame_now(const Bench& bench)
{
    const auto sound = bench.sound();
    if (bench.heard && !bench.players.empty()) {
        return bench.players.front()->position(0).value_or(0);
    }
    if (sound->sounding()) {
        return sound->audition.front()->position(0).value_or(0);
    }
    if (sound->position) {
        return *sound->position;
    }
    return sound->selected ? sound->selected->first : 0;
}

/** @brief Hear one of the row. */
inline void hear(Bench& bench, size_t which)
{
    const auto sound = bench.sound();
    if (which >= bench.row.size()) {
        bench.heard.reset();
        return;
    }
    if (bench.played_from != sound) {
        bench.players.clear();
        const uint32_t channels = std::min(sound->stream->get_num_channels(), 2U);
        for (uint32_t channel = 0; channel < channels; ++channel) {
            bench.players.push_back(create_sampler_from_stream(sound->stream, channel));
        }
        bench.played_from = sound;
    }

    bench.voiced->stop();
    const auto [from, to] = bench.row[which].span();
    for (uint32_t channel = 0; channel < bench.players.size(); ++channel) {
        auto slice = bench.players[channel]->slice_from_range(from, to - 1);
        slice.source_channel = channel;
        bench.players[channel]->play(0, slice);
    }
    bench.heard = which;
    bench.heard_for = 0;
}

inline void hush(Bench& bench)
{
    for (const auto& player : bench.players) {
        player->stop(0);
    }
    bench.heard.reset();
    bench.onward = false;
}

/** @brief Take a find in both windows. */
inline void take(Bench& bench, const Find& one)
{
    const auto [from, to] = one.span();
    bench.voiced->select(from, to);
    bench.sound()->taken.emplace(one.list, one.index);
}

/** @brief Mark a stretch through Voiced, so that it is in its list too. */
inline void mark(Bench& bench, uint64_t from, uint64_t to, std::optional<Outline> outline = {})
{
    const auto sound = bench.sound();
    to = std::min(to, sound->length);
    if (to < from + find.shortest * sound->rate / 4.0) {
        return;
    }
    bench.voiced->select(from, to);
    bench.voiced->mark();
    if (outline && sound->taken) {
        sound->taken->first->regions[sound->taken->second].set(std::move(*outline));
    }
}

/** @brief Put the row together: a new sound beside the others, and the film goes with it. */
inline void put_together(Bench& bench)
{
    const auto sound = bench.sound();
    if (bench.row.empty()) {
        return;
    }
    const auto samples = bench.voiced->samples(sound);
    std::vector<std::vector<double>> out(samples.data.size());
    std::vector<Piece> pieces;

    for (const Find& one : bench.row) {
        const auto [from, to] = one.span();
        const auto seen = seen_at(bench, sound, from);
        const bool drawn = one.region().get<Outline>();
        pieces.push_back({ .from = out.front().size(),
            .length = to - from,
            .seconds = seen.seconds,
            .outline = drawn ? outline_of(one.region()) : *seen.outline });
        for (size_t channel = 0; channel < out.size(); ++channel) {
            const auto& all = std::get<std::vector<double>>(samples.data[channel]);
            out[channel].insert(out[channel].end(), all.begin() + from, all.begin() + to);
        }
    }

    const uint32_t channels = out.size();
    auto stream = std::make_shared<Kakshya::DynamicSoundStream>(Config::get_sample_rate(), channels);
    stream->ensure_capacity(out.front().size());
    stream->write_frames(std::vector<std::span<const double>>(out.begin(), out.end()));
    const auto cut = bench.voiced->add(stream, std::format("cut {}", ++bench.cuts));
    bench.made[cut] = std::move(pieces);
    bench.arriving = cut;
}

/** @brief Put the row in order of something. */
inline void order_by(Bench& bench, const std::function<double(const Find&)>& value)
{
    std::ranges::stable_sort(bench.row, {}, value);
    settle(bench.row);
}

/** @brief How loud a find is. */
inline double loudness(const Bench& bench, const Find& one)
{
    const auto [from, to] = one.span();
    const auto samples = bench.voiced->samples(bench.sound(), Span { from, to });
    const auto& heard = std::get<std::vector<double>>(samples.data.front());
    double sum = 0.0;
    for (const double x : heard) {
        sum += x * x;
    }
    return std::sqrt(sum / std::max<size_t>(heard.size(), 1));
}

/** @brief How much the picture moves in a find. */
inline double movement(const Bench& bench, const Find& one)
{
    const auto sound = bench.sound();
    const auto [from, to] = one.span();
    const double begin = seen_at(bench, sound, from).seconds;
    const uint32_t low = bench.film->moment(begin);
    const uint32_t high = bench.film->moment(begin + (to - from) / sound->rate);
    double sum = 0.0;
    for (uint32_t i = low; i <= high && i < bench.film->held(); ++i) {
        sum += bench.film->movement[i];
    }
    return sum / (high - low + 1);
}

/** @brief The film is whole: show its movement in Voiced as one more curve. */
inline void show_movement(Bench& bench)
{
    const auto& film = *bench.film;
    const double most = std::max(std::ranges::max(film.movement), 1.0e-6);
    auto curve = std::make_shared<Yantra::Common::AudioCurves>();
    curve->name = "movement of the picture";
    curve->lines.emplace_back();
    for (uint32_t i = 0; i < film.held(); ++i) {
        curve->positions.push_back(i / film.rate() * bench.first->rate);
        curve->lines.front().push_back(film.movement[i] / most);
    }
    bench.first->curves.push_back(curve);
}
