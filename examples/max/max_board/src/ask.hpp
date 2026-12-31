#pragma once

#include "chart.hpp"

/** Room for a card and its names, and how many chunks answer a question. */
constexpr struct {
    glm::vec2 cell { 330, 142 };
    size_t alike = 5;
    size_t strips = 3; ///< Answers that Voiced shows at once
} room;

/** @brief How far apart two chunks are in what is heard of them: how loud, bright, high and rough each is among them all. */
inline double apart(const Chunk& one, const Chunk& other)
{
    double sum = 0.0;
    for (const Heard heard : { Heard::LOUD, Heard::BRIGHT, Heard::HIGH, Heard::ROUGH }) {
        const size_t i = std::to_underlying(heard);
        sum += (one.values[i] - other.values[i]) * (one.values[i] - other.values[i]);
    }
    return std::sqrt(sum);
}

/** @brief The chunks most like one, itself first. */
inline std::vector<size_t> alike(const Chunks& chunks, size_t about)
{
    std::vector<size_t> all(chunks.all.size());
    std::ranges::iota(all, 0);
    const size_t count = std::min(all.size(), room.alike + 1);
    std::ranges::partial_sort(all, all.begin() + count, {}, [&](size_t which) {
        return which == about ? -1.0 : apart(chunks.all[about], chunks.all[which]);
    });
    all.resize(count);
    return all;
}

/** @brief The free places on the board nearest a point, going round it. */
inline std::vector<glm::vec2> places_round(const Board& board, glm::vec2 point, size_t count)
{
    std::vector<glm::vec2> free;
    for (float y = 30; y + size.card.y < size.scenes.y - 10; y += room.cell.y) {
        for (float x = 96; x + size.card.x < size.window.x - 60; x += room.cell.x) {
            const glm::vec2 at(x, y);
            const bool taken = std::ranges::any_of(board.cards, [&](const Card& card) {
                return card.there && glm::all(glm::lessThan(glm::abs(card.at - at), size.card + 24.0F));
            });
            if (!taken) {
                free.push_back(at);
            }
        }
    }
    std::ranges::sort(free, {}, [&](glm::vec2 at) { return glm::distance(at, point); });
    free.resize(std::min(free.size(), count));

    // Round the middle of them all, on from where the point is
    const glm::vec2 middle = std::accumulate(free.begin(), free.end(), point) / (free.size() + 1.0F);
    const auto angle = [&](glm::vec2 at) { return std::atan2(at.y - middle.y, at.x - middle.x); };
    std::ranges::sort(free, {}, [&](glm::vec2 at) {
        const float turn = angle(at) - angle(point);
        return turn < 0.0F ? turn + glm::two_pi<float>() : turn;
    });
    return free;
}

/**
 * @brief Lay an answer on the board as a round, from the most alike to the least.
 *
 * A chunk goes on to one place only. One that was in a round already leaves it for
 * this one, so the round it was in leads here.
 */
inline void lay_round(Board& board, const std::vector<size_t>& chunks)
{
    const auto on_board = [&](size_t chunk) {
        return std::ranges::any_of(board.cards, [chunk](const Card& card) { return card.there && !card.film && card.chunk == chunk; });
    };
    const glm::vec2 about = board.cards[*lay(board, chunks.front(), size.window * 0.4F)].at;
    const auto places = places_round(board, about, chunks.size() - std::ranges::count_if(chunks, on_board));
    std::vector<size_t> round;
    for (size_t next = 0; const size_t chunk : chunks) {
        if (const bool there = on_board(chunk); there || next < places.size()) {
            if (const auto which = lay(board, chunk, there ? about : places[next++])) {
                round.push_back(*which);
            }
        }
    }
    disconnect(board, [&](const Cord& cord) { return !cord.heard && std::ranges::contains(round, cord.from); });
    for (size_t i = 0; i < round.size(); ++i) {
        connect(board, { .from = round[i], .to = round[(i + 1) % round.size()] });
    }
    // With something under way, it gets here by itself
    if (board.due.empty() && std::ranges::none_of(board.cards, [](const Card& card) { return card.ends > now(); })) {
        press(board, round.front());
    }
}

/** @brief Ask what is like a chunk. The answer is a list of its own on the sound, and a round on the board. */
inline void ask(Board& board, size_t about)
{
    if (std::ranges::contains(board.questions, about, &Question::about)) {
        return;
    }
    Question question { about, alike(board.chunks, about), std::make_shared<std::vector<Grain>>() };
    for (const size_t chunk : question.alike) {
        question.grains->push_back((*board.chunks.grains)[chunk]);
    }
    auto& lists = board.sound->grains;
    lists.emplace_back(std::format("like {}", about), question.grains);
    if (lists.size() > room.strips + 1) {
        lists.erase(lists.begin() + 1); // the first is every chunk
    }
    lay_round(board, question.alike);
    board.picked = question.alike;
    board.grains->select(question.alike);
    board.questions.push_back(std::move(question));
}

/** @brief The chunk that is taken, whether from all of them or out of an answer. */
inline std::optional<size_t> taken_chunk(const Board& board)
{
    const auto& taken = board.sound->grain_taken;
    if (!taken || taken->first == board.chunks.grains) {
        return taken ? std::optional(taken->second) : std::nullopt;
    }
    const auto from = std::ranges::find(board.questions, taken->first, &Question::grains);
    return from == board.questions.end() ? std::nullopt : std::optional(from->alike[taken->second]);
}
