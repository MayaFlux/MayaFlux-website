#pragma once

#include "bench.hpp"

namespace Forma = Portal::Forma;
using Verts = std::vector<Kakshya::Vertex>;

/** @brief A pixel of the window as Forma counts. */
inline glm::vec2 to_ndc(glm::vec2 pixel)
{
    return pixel / place.window * glm::vec2(2, -2) + glm::vec2(-1, 1);
}

inline glm::vec2 to_pixel(glm::vec2 ndc)
{
    return (ndc - glm::vec2(-1, 1)) * glm::vec2(0.5F, -0.5F) * place.window;
}

inline void box(Verts& out, const Box& box, glm::vec4 color)
{
    for (const glm::vec2 corner : { glm::vec2(0, 0), { 1, 0 }, { 1, 1 }, { 0, 0 }, { 1, 1 }, { 0, 1 } }) {
        out.push_back({ .position = glm::vec3(to_ndc(box.at + corner * box.size), 0.0F),
            .color = color,
            .scalar = 0.0F });
    }
}

inline void ring(Verts& out, std::span<const glm::vec2> pixels, glm::vec4 color, float half = 1.5F)
{
    if (pixels.size() < 2) {
        return;
    }
    std::vector<glm::vec2> points;
    for (const glm::vec2 pixel : pixels) {
        points.push_back(to_ndc(pixel));
    }
    const auto draw = Forma::Geometry::banded(-half, half, [color](glm::vec2, float) { return color; });
    draw(points, 2.0F / place.window, out);
}

/** @brief The part of a moment inside an outline, @p at being where the whole picture would lie. */
inline void cutout(Verts& out, const Outline& outline, uint32_t moment, const Box& at, float light = 1.0F)
{
    for (const auto& triangle : outline.triangles) {
        for (const uint32_t i : triangle) {
            const glm::vec2 point = outline.ring[i];
            out.push_back({ .position = glm::vec3(to_ndc(at.at + point * at.size), 0.0F),
                .color = glm::vec4(glm::vec3(light), 1.0F),
                .scalar = -1.0F - moment,
                .uv = point });
        }
    }
}

inline std::vector<glm::vec2> placed(const Outline& outline, const Box& at)
{
    std::vector<glm::vec2> out;
    for (const glm::vec2 point : outline.ring) {
        out.push_back(at.at + point * at.size);
    }
    return out;
}

/** @brief Where the whole picture has to lie for an outline to fill a box. */
inline Box fitted(const Outline& outline, const Box& into)
{
    glm::vec2 low(1.0F);
    glm::vec2 high(0.0F);
    for (const glm::vec2 point : outline.ring) {
        low = glm::min(low, point);
        high = glm::max(high, point);
    }
    const glm::vec2 cut = (high - low) * place.picture.size;
    const float scale = std::min(into.size.x / cut.x, into.size.y / cut.y);
    const glm::vec2 size = place.picture.size * scale;
    return { into.at + (into.size - cut * scale) * 0.5F - low * size, size };
}

/** @brief The box of one place in the row, smaller as there are more. */
inline Box cell(size_t which, size_t count)
{
    uint32_t across = 1;
    auto size = [&] {
        const float wide = (place.row.size.x - place.gap * (across - 1)) / across;
        return glm::vec2(wide, wide * 9.0F / 16.0F);
    };
    while (std::ceil(1.0F * count / across) * (size().y + place.gap) > place.row.size.y) {
        ++across;
    }
    const glm::vec2 step = size() + place.gap;
    return { place.row.at + glm::vec2(which % across, which / across) * step, size() };
}

inline float x_of(const Bench& bench, uint64_t frame)
{
    return place.strip.at.x + place.strip.size.x * frame / bench.sound()->length;
}

inline uint64_t frame_of(const Bench& bench, float x)
{
    const float share = glm::clamp((x - place.strip.at.x) / place.strip.size.x, 0.0F, 1.0F);
    return share * bench.sound()->length;
}

inline bool is_taken(const Bench& bench, const Find& one)
{
    const auto& taken = bench.sound()->taken;
    return taken && taken->first == one.list && taken->second == one.index;
}

/** @brief The film where the sound is now, and what is being drawn on it. */
inline void draw_picture(Verts& out, const Bench& bench)
{
    const Film& film = *bench.film;
    const auto sound = bench.sound();
    const uint64_t now = frame_now(bench);
    const auto seen = seen_at(bench, sound, now);

    box(out, place.picture, ink.well);
    cutout(out, *seen.outline, film.moment(seen.seconds), place.picture);

    for (const Find& one : bench.row) {
        const auto [from, to] = one.span();
        if (now >= from && now < to && one.region().get<Outline>()) {
            auto edge = placed(outline_of(one.region()), place.picture);
            edge.push_back(edge.front());
            ring(out, edge, is_taken(bench, one) ? ink.taken : ink.drawn);
        }
    }
    const auto drawing = placed({ .ring = bench.line, .triangles = {} }, place.picture);
    ring(out, drawing, ink.taken, 2.0F);
}

/** @brief The film along its sound, and every find under it. */
inline void draw_strip(Verts& out, const Bench& bench)
{
    const auto sound = bench.sound();
    const float tall = place.strip.size.y;
    const float wide = tall * 16.0F / 9.0F;
    const uint32_t count = std::ceil(place.strip.size.x / wide);
    const float each = place.strip.size.x / count;
    for (uint32_t i = 0; i < count; ++i) {
        const auto seen = seen_at(bench, sound, sound->length * (2 * i + 1) / (2 * count));
        const Box at { place.strip.at + glm::vec2(i * each, 0), { each - 1, tall } };
        cutout(out, whole_picture, bench.film->moment(seen.seconds), at, 0.7F);
    }

    std::vector<uint64_t> lanes;
    box(out, place.marks, ink.well);
    auto in_time = bench.row;
    std::ranges::stable_sort(in_time, {}, &Find::span);
    for (const Find& one : in_time) {
        const auto [from, to] = one.span();
        const size_t lane = std::ranges::find_if(lanes, [from](uint64_t end) { return end <= from; }) - lanes.begin();
        if (lane == lanes.size()) {
            lanes.push_back(0);
        }
        lanes[lane] = to;
        const glm::vec2 at(x_of(bench, from), place.marks.at.y + 4 + lane * (place.lane + 3));
        const auto color = one.region().get<Outline>() ? ink.drawn : ink.found;
        box(out, { at, { std::max(x_of(bench, to) - at.x, 2.0F), place.lane } },
            is_taken(bench, one) ? ink.taken : color);
    }

    if (bench.stretch_from) {
        const float a = x_of(bench, *bench.stretch_from);
        box(out, { { std::min(a, bench.hand.x), place.strip.at.y }, { std::abs(bench.hand.x - a), tall } },
            { glm::vec3(ink.taken), 0.4F });
    }
    box(out, { { x_of(bench, frame_now(bench)) - 1, place.strip.at.y }, { 2, tall + place.marks.size.y + 4 } }, ink.line);
}

/** @brief Every find as a small running picture, in the order it will be heard. */
inline void draw_row(Verts& out, const Bench& bench)
{
    const auto sound = bench.sound();
    for (size_t i = 0; i < bench.row.size(); ++i) {
        const Find& one = bench.row[i];
        const auto [from, to] = one.span();
        Box at = cell(i, bench.row.size());
        const bool lifted = bench.carried == one;
        box(out, at, ink.well);
        if (lifted) {
            at.at = bench.hand - at.size * 0.5F;
        }

        const uint64_t running = bench.ticks * sound->rate / 60.0;
        const uint64_t frame = bench.heard == i ? frame_now(bench) : from + running % (to - from);
        const auto seen = seen_at(bench, sound, std::clamp(frame, from, to - 1));
        const Outline& outline = one.region().get<Outline>() ? outline_of(one.region()) : *seen.outline;
        const Box inner { at.at + 3.0F, at.size - 6.0F };
        const Box whole = fitted(outline, inner);
        cutout(out, outline, bench.film->moment(seen.seconds), whole, bench.heard && bench.heard != i ? 0.45F : 1.0F);

        if (is_taken(bench, one) || bench.heard == i) {
            auto edge = placed(outline, whole);
            edge.push_back(edge.front());
            ring(out, edge, ink.taken);
        }
    }
}
