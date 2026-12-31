#pragma once

#include "board.hpp"

namespace Forma = Portal::Forma;
using Verts = std::vector<Kakshya::Vertex>;

/** Pixels, from the top left. */
constexpr struct {
    glm::vec2 window { 1500, 900 };
    glm::vec2 card { 208, 104 };
    glm::vec2 scenes { 20, 762 }; ///< The film's stretches lie along the foot
    float scene = 56.0F; ///< And are this tall
    glm::vec2 screen { 1280, 720 }; ///< The film's own window
    float port = 6.0F;
    float reach = 14.0F; ///< This near, a port or a cord is meant
} size;

constexpr struct {
    glm::vec4 paper { 0.010F, 0.010F, 0.013F, 1.0F };
    glm::vec4 card { 0.030F, 0.030F, 0.036F, 1.0F };
    glm::vec4 edge { 0.13F, 0.13F, 0.15F, 1.0F };
    glm::vec4 wave { 0.42F, 0.41F, 0.38F, 1.0F };
    glm::vec4 sound { 0.86F, 0.84F, 0.78F, 1.0F };
    std::array<glm::vec4, 5> heard { {
        { 0.90F, 0.32F, 0.08F, 1.0F },
        { 0.90F, 0.68F, 0.10F, 1.0F },
        { 0.12F, 0.62F, 0.80F, 1.0F },
        { 0.62F, 0.20F, 0.72F, 1.0F },
        { 0.20F, 0.62F, 0.28F, 1.0F },
    } };
} ink;

inline glm::vec2 to_ndc(glm::vec2 pixel)
{
    return pixel / size.window * glm::vec2(2, -2) + glm::vec2(-1, 1);
}

inline glm::vec2 to_pixel(glm::vec2 ndc)
{
    return (ndc - glm::vec2(-1, 1)) * glm::vec2(0.5F, -0.5F) * size.window;
}

/** @brief Where a port is. The first of each side is the sound's, at the height of the middle of the wave. */
inline glm::vec2 outlet(const Card& card, std::optional<Heard> heard)
{
    const float row = heard ? 1.0F + std::to_underlying(*heard) : 0.0F;
    return card.at + glm::vec2(size.card.x, 12 + row * 16);
}

inline glm::vec2 inlet(const Card& card, std::optional<Shaped> shapes)
{
    const float row = shapes ? 1.0F + std::to_underlying(*shapes) : 0.0F;
    return card.at + glm::vec2(0, 12 + row * 16);
}

inline glm::vec4 color_of(const std::optional<Heard>& heard)
{
    return heard ? ink.heard[std::to_underlying(*heard)] : ink.sound;
}

inline void box(Verts& out, glm::vec2 at, glm::vec2 wide, glm::vec4 color)
{
    for (const glm::vec2 corner : { glm::vec2(0, 0), { 1, 0 }, { 1, 1 }, { 0, 0 }, { 1, 1 }, { 0, 1 } }) {
        out.push_back({ .position = glm::vec3(to_ndc(at + corner * wide), 0.0F), .color = color, .scalar = 0.0F });
    }
}

/** @brief A moment of the film in a box of any window. */
inline void picture(Verts& out, const Film& film, uint32_t moment, glm::vec2 at, glm::vec2 wide, glm::vec2 window, float light)
{
    for (const glm::vec2 corner : { glm::vec2(0, 0), { 1, 0 }, { 1, 1 }, { 0, 0 }, { 1, 1 }, { 0, 1 } }) {
        const glm::vec2 point = (at + corner * wide) / window * glm::vec2(2, -2) + glm::vec2(-1, 1);
        out.push_back({ .position = glm::vec3(point, 0.0F),
            .color = glm::vec4(glm::vec3(light), 1.0F),
            .scalar = -1.0F - moment,
            .uv = 0.5F + (corner - 0.5F) * film.inside });
    }
}

/** @brief How wide the film is when it is this tall. */
inline float width_at(const Film& film, float tall)
{
    return tall * keep.width * film.inside.x / (keep.height * film.inside.y);
}

inline void disc(Verts& out, glm::vec2 at, float radius, glm::vec4 color)
{
    constexpr int sides = 18;
    const auto rim = [&](int i) {
        const float turn = glm::two_pi<float>() * i / sides;
        return at + radius * glm::vec2(std::cos(turn), std::sin(turn));
    };
    for (int i = 0; i < sides; ++i) {
        for (const glm::vec2 point : { at, rim(i), rim(i + 1) }) {
            out.push_back({ .position = glm::vec3(to_ndc(point), 0.0F), .color = color, .scalar = 0.0F });
        }
    }
}

/** @brief A cord hangs between two ports, and further out when it has to go back. */
inline std::vector<glm::vec2> hung(glm::vec2 a, glm::vec2 b)
{
    const float out = std::clamp(std::abs(b.x - a.x) * 0.5F, 50.0F, 170.0F);
    const float sag = b.x < a.x ? 90.0F : 24.0F;
    std::vector<glm::vec2> points;
    for (int i = 0; i <= 32; ++i) {
        const float t = i / 32.0F;
        const glm::vec2 c = a + glm::vec2(out, sag);
        const glm::vec2 d = b + glm::vec2(-out, sag);
        const float u = 1.0F - t;
        points.push_back(u * u * u * a + 3 * u * u * t * c + 3 * u * t * t * d + t * t * t * b);
    }
    return points;
}

inline std::vector<glm::vec2> points_of(const Board& board, const Cord& cord)
{
    const auto into = cord.heard ? std::optional(cord.shapes) : std::nullopt;
    return hung(outlet(board.cards[cord.from], cord.heard), inlet(board.cards[cord.to], into));
}

inline void line(Verts& out, const std::vector<glm::vec2>& points, glm::vec4 color, float half)
{
    const auto side = [&](size_t i) {
        const glm::vec2 along = points[std::min(i + 1, points.size() - 1)] - points[i ? i - 1 : 0];
        return glm::vec2(-along.y, along.x) / std::max(glm::length(along), 0.001F) * half;
    };
    for (size_t i = 0; i + 1 < points.size(); ++i) {
        const glm::vec2 a = side(i);
        const glm::vec2 b = side(i + 1);
        for (const glm::vec2 point : { points[i] - a, points[i] + a, points[i + 1] + b,
                 points[i] - a, points[i + 1] + b, points[i + 1] - b }) {
            out.push_back({ .position = glm::vec3(to_ndc(point), 0.0F), .color = color, .scalar = 0.0F });
        }
    }
}

/** @brief How far through its chunk a card is, or nothing while it is silent. */
inline std::optional<float> progress(const Card& card)
{
    const uint64_t at = now();
    if (at < card.begins || at >= card.ends) {
        return std::nullopt;
    }
    return 1.0F * (at - card.begins) / (card.ends - card.begins);
}

inline void draw_cord(Verts& out, const Board& board, const Cord& cord)
{
    const auto points = points_of(board, cord);
    const Card& from = board.cards[cord.from];
    const float value = cord.heard ? from.passes[std::to_underlying(*cord.heard)] : 0.6F;
    const auto going = progress(from);
    glm::vec4 color = color_of(cord.heard);
    color.a = going ? 1.0F : 0.45F;
    line(out, points, color, cord.heard ? 0.8F + 2.6F * value : 1.6F);
    if (going) {
        disc(out, points[*going * (points.size() - 1)], cord.heard ? 3.0F + 5.0F * value : 6.0F, color);
    }
}

/** @brief The moment of the film a card shows: where it is, or where it begins. */
inline uint32_t moment_of(const Board& board, const Card& card)
{
    const Chunk& chunk = board.chunk_of(card);
    const double into = progress(card).value_or(0.0F) * chunk.length * card.shape.share;
    return board.film->moment((chunk.from + into) / board.sound->rate);
}

/** @brief The wave of a sound, bright as far as it has got and dim past the part that is played. */
inline void draw_wave(Verts& out, const Board& board, const Card& card)
{
    const Chunk& chunk = board.chunk_of(card);
    const auto going = progress(card);
    constexpr float left = 14.0F;
    constexpr float right = 64.0F;
    const float wide = (size.card.x - left - right) / chunk.shape.size();
    const float middle = card.at.y + size.card.y * 0.5F;
    for (size_t i = 0; i < chunk.shape.size(); ++i) {
        const float share = (i + 0.5F) / chunk.shape.size();
        const float tall = std::max(chunk.shape[i] / board.sound->peak * card.shape.level * 46.0, 1.0);
        glm::vec4 color = ink.wave;
        if (share > card.shape.share) {
            color.a = 0.15F;
        } else if (going && share <= *going * card.shape.share) {
            color = ink.sound;
        }
        box(out, { card.at.x + left + i * wide, middle - tall }, { wide - 0.6F, tall * 2 }, color);
    }
}

/** @brief A card: the chunk as it is told to play, what comes in at the left and what is found in it at the right. */
inline void draw_card(Verts& out, const Board& board, const Card& card)
{
    const auto going = progress(card);
    box(out, card.at - 1.0F, size.card + 2.0F, going ? ink.sound : ink.edge);
    box(out, card.at, size.card, ink.card);

    if (card.film) {
        const float tall = size.card.y - 12;
        const float wide = std::min(width_at(*board.film, tall), 128.0F);
        picture(out, *board.film, moment_of(board, card), card.at + glm::vec2(14, 6), { wide, wide * tall / width_at(*board.film, tall) },
            size.window, going ? card.shape.level : 0.45);
    } else {
        draw_wave(out, board, card);
    }

    for (size_t i = 0; i < heard_names.size(); ++i) {
        const glm::vec2 port = outlet(card, Heard { static_cast<uint8_t>(i) });
        const float long_as = 44.0F * card.passes[i];
        box(out, port + glm::vec2(-8 - long_as, -3), { long_as, 6 }, ink.heard[i]);
        disc(out, port, size.port, ink.heard[i]);
    }
    disc(out, outlet(card, {}), size.port + 1, ink.sound);
    disc(out, inlet(card, {}), size.port + 1, ink.sound);
    for (size_t i = 0; i < shaped_names.size(); ++i) {
        const Shaped shapes { static_cast<uint8_t>(i) };
        const auto held = std::ranges::find_if(board.cords, [&](const Cord& cord) {
            return cord.heard && cord.shapes == shapes && &board.cards[cord.to] == &card;
        });
        disc(out, inlet(card, shapes), size.port, held == board.cords.end() ? ink.edge : color_of(held->heard));
    }
}

/** @brief How far apart the film's stretches lie along the foot. */
inline float scene_step(const Board& board)
{
    return (size.window.x - 2 * size.scenes.x) / std::max<size_t>(board.scenes.all.size(), 1);
}

inline void draw_scenes(Verts& out, const Board& board)
{
    const float step = scene_step(board);
    const float wide = std::min(width_at(*board.film, size.scene), step - 3);
    for (size_t i = 0; i < board.scenes.all.size(); ++i) {
        const Chunk& scene = board.scenes.all[i];
        const uint32_t middle = board.film->moment((scene.from + scene.length * 0.5) / board.sound->rate);
        const bool lies = std::ranges::any_of(board.cards, [i](const Card& card) { return card.film && card.there && card.chunk == i; });
        const float tall = size.scene * wide / width_at(*board.film, size.scene);
        picture(out, *board.film, middle, size.scenes + glm::vec2(i * step, 0), { wide, tall }, size.window, lies ? 0.9F : 0.35F);
    }
}

/** @brief The film's window: whatever runs, as light as it is told and where it is told. */
inline void draw_screen(Verts& out, const Board& board)
{
    const float tall = size.screen.y * 0.86F;
    const float wide = width_at(*board.film, tall);
    for (const Card& card : board.cards) {
        if (card.film && card.there && progress(card)) {
            const glm::vec2 at((size.screen.x - wide) * card.shape.place, (size.screen.y - tall) * 0.5F);
            picture(out, *board.film, moment_of(board, card), at, { wide, tall }, size.screen, card.shape.level);
        }
    }
}

inline void draw_board(Verts& out, const Board& board)
{
    box(out, {}, size.window, ink.paper);
    if (board.film) {
        draw_scenes(out, board);
    }
    for (const Card& card : board.cards) {
        if (card.there) {
            draw_card(out, board, card);
        }
    }
    for (const Cord& cord : board.cords) {
        draw_cord(out, board, cord);
    }
    if (board.pulling) {
        line(out, hung(outlet(board.cards[board.pulling->from], board.pulling->heard), board.hand),
            color_of(board.pulling->heard), 1.8F);
    }
}
