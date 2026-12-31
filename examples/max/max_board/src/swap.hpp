#pragma once

#include "ask.hpp"

/** @brief The chunk that stands most nearly where another stood in its own recording, among those not taken yet. */
inline size_t standing_at(const Chunks& chunks, const Values& stands, const std::vector<size_t>& taken)
{
    size_t nearest = 0;
    double least = std::numeric_limits<double>::max();
    for (size_t which = 0; which < chunks.all.size(); ++which) {
        const Values& values = chunks.all[which].values;
        const double away = std::transform_reduce(values.begin(), values.end(), stands.begin(), 0.0, std::plus {},
            [](double one, double other) { return (one - other) * (one - other); });
        if (away < least && !std::ranges::contains(taken, which)) {
            least = away;
            nearest = which;
        }
    }
    return nearest;
}

/** @brief Open the space a recording's chunks are seen in, the first time it is wanted. */
inline void open_space(const std::shared_ptr<Voiced::VoicedWorkflow>& voiced, Recording& of)
{
    if (of.grains) {
        return;
    }
    of.grains = std::make_shared<Granular::GrainView>(get_scheduler(), get_buffer_manager(), of.sound,
        [voiced](std::shared_ptr<Kakshya::DynamicSoundStream> rendered, std::string called) {
            voiced->add(std::move(rendered), std::move(called));
        }, "Grains of the " + of.name);
    of.grains->use(of.chunks.grains);
}

/**
 * @brief Take the recording out, and put the other one in under the same board.
 *
 * Every card and every cord stays. A card asks the new recording for the chunk that
 * stands where its own did: as loud among these as that was among those, as bright,
 * high, rough and long. Put the first one back, and every card finds its own again.
 */
inline void swap_recording(Board& board)
{
    if (!board.other.sound) {
        return;
    }
    const auto going = std::ranges::find_if(board.cards, [](const Card& card) { return !card.film && card.ends > now(); });
    const std::optional<size_t> on = going == board.cards.end() ? std::nullopt : std::optional<size_t>(going - board.cards.begin());
    silence(board);
    for (const Card& card : board.cards) {
        if (!card.film) {
            board.grains->disconnect({ card.chunk });
        }
    }
    std::swap<Recording>(board, board.other);
    open_space(board.voiced, board);

    std::vector<size_t> taken;
    for (Card& card : board.cards) {
        if (!card.film) {
            card.chunk = standing_at(board.chunks, card.stands, taken);
            card.passes = board.chunk_of(card).values;
            taken.push_back(card.chunk);
        }
    }
    for (const Cord& cord : board.cords) {
        link_grains(board, cord);
    }
    board.voiced->activate(board.sound);
    if (on) {
        press(board, *on);
    }
}
