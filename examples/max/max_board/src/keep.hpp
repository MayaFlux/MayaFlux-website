#pragma once

#include "MayaFlux/Transitive/IO/JSONSerializer.hpp"

#include "swap.hpp"

/** A box as it is kept: where it lies, and where its chunk stood among the others. No sound, and not which chunk it was. */
struct KeptBox {
    glm::vec2 at {};
    bool film {};
    double loud {};
    double bright {};
    double high {};
    double rough {};
    double lasting {};
};

/** A cord as it is kept, in the words that stand beside the ports. With nothing carried it passes the sound. */
struct KeptCord {
    size_t from {};
    size_t to {};
    std::optional<std::string> carries;
    std::optional<std::string> shapes;
};

/** A whole board. */
struct KeptBoard {
    std::vector<KeptBox> boxes;
    std::vector<KeptCord> cords;
};

MF_DESCRIBE(KeptBox)
MF_DESCRIBE(KeptCord)
MF_DESCRIBE(KeptBoard)

inline KeptBoard kept(const Board& board)
{
    KeptBoard out;
    std::vector<size_t> number(board.cards.size());
    for (size_t i = 0; i < board.cards.size(); ++i) {
        const Card& card = board.cards[i];
        if (!card.there) {
            continue;
        }
        number[i] = out.boxes.size();
        Values stands = card.stands;
        for (double& value : stands) {
            value = std::round(value * 1000.0) / 1000.0; // near enough to find it again, and it can be read
        }
        const auto& [loud, bright, high, rough, lasting] = stands;
        out.boxes.push_back({ glm::round(card.at), card.film, loud, bright, high, rough, lasting });
    }
    for (const Cord& cord : board.cords) {
        KeptCord one { .from = number[cord.from], .to = number[cord.to] };
        if (cord.heard) {
            one.carries = heard_names[std::to_underlying(*cord.heard)];
            one.shapes = shaped_names[std::to_underlying(cord.shapes)];
        }
        out.cords.push_back(std::move(one));
    }
    return out;
}

/** @brief Which of some names a word is, and the first of them for a word that is none. */
template <typename Port, size_t Count>
Port port_named(const std::array<const char*, Count>& names, const std::string& word)
{
    const auto found = std::ranges::find(names, word);
    return Port { static_cast<uint8_t>(found == names.end() ? 0 : found - names.begin()) };
}

/** @brief Lay a kept board out in place of the one there is. Every box finds its chunk in the recording that is in. */
inline void lay_out(Board& board, const KeptBoard& from)
{
    if (board.scenes.all.empty() && std::ranges::any_of(from.boxes, &KeptBox::film)) {
        return; // the film is still being read
    }
    const bool going = std::ranges::any_of(board.cards, [](const Card& card) { return card.ends > now(); });
    silence(board);
    disconnect(board, [](const Cord&) { return true; });
    board.cards.clear();
    board.moving.reset();
    board.pulling.reset();

    std::array<std::vector<size_t>, 2> taken;
    for (const KeptBox& box : from.boxes) {
        const Chunks& chunks = box.film ? board.scenes : board.chunks;
        if (board.cards.size() == most.cards) {
            break;
        }
        const Values stands { box.loud, box.bright, box.high, box.rough, box.lasting };
        const size_t chunk = standing_at(chunks, stands, taken[box.film]);
        taken[box.film].push_back(chunk);
        board.cards.push_back({ .chunk = chunk, .film = box.film, .at = box.at, .passes = chunks.all[chunk].values, .stands = stands });
    }
    for (const KeptCord& cord : from.cords) {
        if (cord.from >= board.cards.size() || cord.to >= board.cards.size()) {
            continue;
        }
        Cord one { .from = cord.from, .to = cord.to };
        if (cord.carries) {
            one.heard = port_named<Heard>(heard_names, *cord.carries);
            one.shapes = port_named<Shaped>(shaped_names, cord.shapes.value_or(""));
        }
        connect(board, one);
    }
    if (going && !board.cards.empty()) {
        press(board, 0);
    }
}

inline std::string board_file(size_t number)
{
    return std::format("{}/boards/{}.json", Config::project_root(), number);
}

/** @brief Keep the board under the first number that is free, as a file that can be read. */
inline void keep_board(const Board& board)
{
    size_t number = 1;
    while (std::filesystem::exists(board_file(number))) {
        ++number;
    }
    if (number > 9) {
        MF_WARN(Journal::Component::USER, Journal::Context::Runtime, "Nine boards are kept already, in {}/boards", Config::project_root());
        return;
    }
    std::filesystem::create_directories(std::filesystem::path(board_file(number)).parent_path());
    IO::JSONSerializer json;
    if (json.write(board_file(number), kept(board))) {
        MF_PRINT("This board is number {}", number);
    } else {
        MF_ERROR(Journal::Component::USER, Journal::Context::Runtime, "The board was not kept: {}", json.last_error());
    }
}

/** @brief Go to a board that was kept, now or another day. */
inline void go_to(Board& board, size_t number)
{
    if (!std::filesystem::exists(board_file(number))) {
        return;
    }
    IO::JSONSerializer json;
    if (const auto from = json.read<KeptBoard>(board_file(number))) {
        lay_out(board, *from);
    } else {
        MF_ERROR(Journal::Component::USER, Journal::Context::Runtime, "Board {} cannot be read: {}", number, json.last_error());
    }
}
