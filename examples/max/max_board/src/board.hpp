#pragma once

#include "film.hpp"

/** A chunk on the board, of the sound or of the film. */
struct Card {
    size_t chunk {};
    bool film {};
    glm::vec2 at {};
    Values passes {}; ///< What it passes on: as it last sounded
    Values stands {}; ///< Where its chunk stood among the others when it was laid
    Shape shape;
    uint64_t begins {};
    uint64_t ends {};
    uint32_t turn {}; ///< Which of its two voices is next
    bool there { true };
};

/** A cord. With nothing heard it passes the sound itself. */
struct Cord {
    size_t from {};
    size_t to {};
    std::optional<Heard> heard;
    Shaped shapes {};

    bool operator==(const Cord&) const = default;
};

/** What was asked about a chunk: which others are most like it. */
struct Question {
    size_t about {};
    std::vector<size_t> alike; ///< The one asked about first, then from most to least alike
    std::shared_ptr<std::vector<Grain>> grains; ///< The same, as a list any window can show
};

/** One recording: its chunks, the space it is seen in, the voices that sound it, and what was asked about it. */
struct Recording {
    std::string name;
    Sound sound;
    Chunks chunks;
    std::shared_ptr<Granular::GrainView> grains; ///< None until it is first seen
    std::vector<std::shared_ptr<Kriya::SamplingPipeline>> outputs;
    std::vector<Question> questions;
    std::vector<size_t> picked;
    std::optional<size_t> lit; ///< The chunk last shown as taken, in every window
};

/** The board: which chunks lie on it and what is corded to what. The recording they are of can be taken out. */
struct Board : Recording {
    Recording other;
    std::shared_ptr<Voiced::VoicedWorkflow> voiced;
    std::shared_ptr<Film> film;
    Chunks scenes; ///< The film cut up, once it is whole

    std::vector<Card> cards;
    std::vector<Cord> cords;
    std::vector<std::pair<size_t, uint64_t>> due; ///< Cards, and the sample each begins at
    uint64_t sounded {}; ///< How many chunks have been played

    std::optional<size_t> moving;
    glm::vec2 grip {};
    std::optional<Cord> pulling; ///< A cord on its way, from a card to the hand
    glm::vec2 hand {};

    [[nodiscard]] const Chunks& material(const Card& card) const { return card.film ? scenes : chunks; }
    [[nodiscard]] const Chunk& chunk_of(const Card& card) const { return material(card).all[card.chunk]; }
};

constexpr struct {
    size_t cards = 48;
    double ahead = 0.08; ///< Seconds that voices are started before they sound
} most;

inline uint64_t now()
{
    return get_scheduler()->current_units();
}

/** @brief Two voices for every card there can be, on two outputs, so that nothing is made while it plays. */
inline void make_voices(Recording& of)
{
    for (uint32_t output = 0; output < 2; ++output) {
        auto voices = create_sampler_from_stream(of.sound->stream, output);
        for (size_t slot = 0; slot < most.cards * 2; ++slot) {
            auto slice = voices->slice_from_range(0, 64);
            slice.source_channel = std::min(output, of.sound->stream->get_num_channels() - 1);
            voices->load(slot, slice);
        }
        voices->build();
        of.outputs.push_back(voices);
    }
}

/** @brief What the cords that reach a card make of it. Several to one inlet are averaged. */
inline Shape shape_of(const Board& board, size_t card)
{
    std::array<double, shaped_names.size()> sum {};
    std::array<double, shaped_names.size()> count {};
    for (const Cord& cord : board.cords) {
        if (cord.to == card && cord.heard) {
            const size_t inlet = std::to_underlying(cord.shapes);
            sum[inlet] += board.cards[cord.from].passes[std::to_underlying(*cord.heard)];
            count[inlet] += 1.0;
        }
    }
    const auto given = [&](Shaped inlet, double otherwise, auto map) {
        const size_t i = std::to_underlying(inlet);
        return count[i] > 0.0 ? map(sum[i] / count[i]) : otherwise;
    };

    Shape shape;
    shape.level = given(Shaped::LEVEL, 0.8, [](double x) { return std::lerp(reach.quiet, reach.loud, x); });
    shape.speed = given(Shaped::SPEED, 1.0, [](double x) { return std::exp2((x - 0.5) * reach.octaves); });
    shape.place = given(Shaped::PLACE, 0.5, [](double x) { return x; });
    shape.share = given(Shaped::SHARE, 1.0, [](double x) { return std::lerp(reach.least, 1.0, x); });
    return shape;
}

/** @brief Take a chunk of the sound, which is what every window over it lights. */
inline void show_taken(Board& board, size_t chunk)
{
    board.lit = chunk;
    board.sound->grain_taken.emplace(board.chunks.grains, chunk);
    if (const auto lanes = board.voiced->view(board.sound)) {
        lanes->draw();
    }
}

/** @brief Hand a sound to one of its card's two voices, on both outputs. */
inline void start_voice(Board& board, Card& card, size_t which, uint64_t frames, double lasts)
{
    const Chunk& chunk = board.chunk_of(card);
    const auto envelope = std::make_shared<const Kinesis::TimeMap>(Kinesis::TimeMap {
        [lasts](double t) { return std::clamp(std::min(t, lasts - t) / reach.fade, 0.0, 1.0); } });
    const size_t slot = which * 2 + card.turn;
    card.turn = 1 - card.turn;
    const uint64_t from_now = card.begins - std::min(card.begins, now());
    const double angle = card.shape.place * glm::half_pi<double>();
    for (size_t output = 0; output < board.outputs.size(); ++output) {
        auto& slice = board.outputs[output]->slice(slot);
        slice.region = Kakshya::Region::audio_span(chunk.from, chunk.from + frames - 1,
            0, board.sound->stream->get_num_channels() - 1);
        slice.speed = card.shape.speed;
        slice.scale = card.shape.level * (output ? std::sin(angle) : std::cos(angle));
        slice.envelope = envelope;
        board.outputs[output]->trigger(slot, from_now);
    }
    show_taken(board, card.chunk);
}

/** @brief Start a card at a sample, shaped by what reaches it, and go on along its white cords. */
inline void sound_card(Board& board, size_t which, uint64_t at)
{
    Card& card = board.cards[which];
    const Chunk& chunk = board.chunk_of(card);
    const double rate = board.sound->rate;

    card.shape = shape_of(board, which);
    card.passes = card.film ? as_shown(board.scenes, chunk, card.shape) : as_sounded(board.chunks, chunk, card.shape);
    const uint64_t frames = std::max<uint64_t>(chunk.length * card.shape.share, 256);
    const double lasts = frames / card.shape.speed / rate;
    card.begins = at;
    card.ends = at + lasts * rate;

    if (!card.film) {
        start_voice(board, card, which, frames, lasts);
    }

    ++board.sounded;
    const uint64_t overlap = reach.fade * rate;
    for (const Cord& cord : board.cords) {
        if (cord.from == which && !cord.heard) {
            board.due.emplace_back(cord.to, card.ends - overlap);
        }
    }
}

/** @brief Start whatever is due soon. A card that still sounds then is left to finish. */
inline void go_on(Board& board)
{
    const uint64_t until = now() + most.ahead * board.sound->rate;
    std::vector<std::pair<size_t, uint64_t>> soon;
    std::erase_if(board.due, [&](const auto& one) {
        if (one.second < until) {
            soon.push_back(one);
        }
        return one.second < until;
    });
    std::ranges::sort(soon, {}, &std::pair<size_t, uint64_t>::second);
    const uint64_t overlap = reach.fade * board.sound->rate;
    for (const auto& [which, at] : soon) {
        const Card& card = board.cards[which];
        if (card.there && at + overlap + 1 >= card.ends) {
            sound_card(board, which, std::max(at, now()));
        }
    }
}

inline void press(Board& board, size_t which)
{
    board.due.emplace_back(which, std::max(now() + 512, board.cards[which].ends));
}

inline void silence(Board& board)
{
    board.due.clear();
    for (const auto& output : board.outputs) {
        for (size_t slot = 0; slot < board.cards.size() * 2; ++slot) {
            output->stop(slot);
        }
    }
    for (Card& card : board.cards) {
        card.ends = 0;
    }
}

/** @brief Lay a chunk on the board, or find it there. */
inline std::optional<size_t> lay(Board& board, size_t chunk, glm::vec2 at, bool film = false)
{
    for (size_t i = 0; i < board.cards.size(); ++i) {
        if (board.cards[i].chunk == chunk && board.cards[i].film == film) {
            if (!board.cards[i].there) {
                board.cards[i].there = true;
                board.cards[i].at = at;
            }
            return i;
        }
    }
    const auto& all = film ? board.scenes.all : board.chunks.all;
    if (chunk >= all.size() || board.cards.size() >= most.cards) {
        return std::nullopt;
    }
    board.cards.push_back({ .chunk = chunk, .film = film, .at = at, .passes = all[chunk].values, .stands = all[chunk].values });
    return board.cards.size() - 1;
}

/** @brief A white cord between two sounds is a connection in the grain space too. */
inline void link_grains(Board& board, const Cord& cord)
{
    const Card& from = board.cards[cord.from];
    const Card& to = board.cards[cord.to];
    if (!cord.heard && !from.film && !to.film) {
        board.grains->connect(from.chunk, to.chunk);
    }
}

inline void connect(Board& board, const Cord& cord)
{
    if (std::ranges::contains(board.cords, cord)) {
        return;
    }
    board.cords.push_back(cord);
    link_grains(board, cord);
}

/** @brief Take cords out, and make the grain space's connections of a chunk agree. */
inline void disconnect(Board& board, const std::function<bool(const Cord&)>& gone)
{
    std::vector<size_t> touched;
    std::erase_if(board.cords, [&](const Cord& cord) {
        const bool out = gone(cord);
        if (out && !cord.heard && !board.cards[cord.from].film) {
            touched.push_back(cord.from);
        }
        return out;
    });
    for (const size_t from : touched) {
        board.grains->disconnect({ board.cards[from].chunk });
        for (const Cord& cord : board.cords) {
            if (cord.from == from) {
                link_grains(board, cord);
            }
        }
    }
}

inline void take_off(Board& board, size_t which)
{
    board.cards[which].there = false;
    disconnect(board, [which](const Cord& cord) { return cord.from == which || cord.to == which; });
}
