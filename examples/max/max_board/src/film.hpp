#pragma once

#include "chunks.hpp"

/** How a film is held: every moment of it on the graphics card, small. */
constexpr struct {
    uint32_t width = 640;
    uint32_t height = 360;
    uint32_t moments = 860; ///< A longer film keeps every second or third frame
    double from = 13.1; ///< Seconds of titles before the dance
    double seconds = 20.4; ///< And how long the dance is
    uint32_t each_tick = 8; ///< Frames taken in between two pictures
    uint32_t patience = 180; ///< Ticks without a new frame before the film counts as over
    double shortest = 0.9; ///< Seconds from one cut to the next, at the least
} keep;

/** What is seen in a picture, in the places of what is heard in a sound. */
constexpr std::array<const char*, 5> seen_names { "moves", "light", "warm", "detail", "long" };

/** A film with every moment at hand, and what was seen in each. */
struct Film {
    std::shared_ptr<Kakshya::VideoFileContainer> file;
    std::shared_ptr<Buffers::TextureArrayBuffer> moments;
    std::shared_ptr<Core::VKImage> passing;
    std::vector<uint8_t> before;
    std::vector<std::array<double, 4>> seen; ///< Movement, light, warmth and detail, by moment
    glm::vec2 inside { 1.0F }; ///< The part of a moment the picture fills, about its middle
    uint32_t step { 1 };
    uint32_t frames {}; ///< The frame of the file to stop at
    uint32_t next {}; ///< The frame of the file to take in
    uint32_t waited {};
    bool whole {};

    [[nodiscard]] double rate() const { return file->get_frame_rate() / step; }
    [[nodiscard]] uint32_t held() const { return seen.size(); }
    [[nodiscard]] uint32_t moment(double seconds) const
    {
        const uint32_t at = std::max(seconds, 0.0) * rate();
        return std::min(at, std::max(held(), 1U) - 1U);
    }
};

inline std::shared_ptr<Film> open_film(const std::string& path)
{
    auto film = std::make_shared<Film>();
    film->file = get_io_manager()->load_video(path, { .target_width = 0, .target_height = 0 }).first;
    if (!film->file) {
        return nullptr;
    }
    const uint32_t wide = film->file->get_width();
    const uint32_t tall = film->file->get_height();
    const glm::vec2 shape = glm::vec2(wide, tall) / glm::vec2(keep.width, keep.height);
    film->inside = shape / std::max(shape.x, shape.y);

    film->next = keep.from * film->file->get_frame_rate();
    const uint32_t most = film->next + keep.seconds * film->file->get_frame_rate();
    film->frames = std::min<uint32_t>(film->file->get_total_source_frames(), most);
    film->step = (film->frames - film->next + keep.moments - 1) / keep.moments;
    film->moments = vega.TextureArrayBuffer(Kakshya::VideoStreamSpec {
                        .width = keep.width,
                        .height = keep.height,
                        .format = Portal::Graphics::ImageFormat::RGBA8,
                        .ring_frames = keep.moments })
        | Graphics;
    film->moments->set_fit(Portal::Graphics::FitMode::CONTAIN);
    film->passing = Portal::Graphics::get_texture_manager().create_2d(wide, tall);
    return film;
}

/** @brief Movement since the picture before, light, warmth and detail, each on a coarse grid. */
inline std::array<double, 4> look_at(std::span<const uint8_t> now, std::span<const uint8_t> before)
{
    constexpr size_t stride = 4 * 13;
    std::array<double, 4> sum {};
    for (size_t i = 0; i + 8 < now.size(); i += stride) {
        const int green = now[i + 1];
        sum[0] += before.size() == now.size() ? std::abs(green - before[i + 1]) : 0;
        sum[1] += green;
        sum[2] += 128 + (now[i] - now[i + 2]) / 2;
        sum[3] += std::abs(green - now[i + 5]);
    }
    for (double& one : sum) {
        one *= 1.0 * stride / now.size();
    }
    return sum;
}

/**
 * @brief Take in the next few frames.
 * @return True once, when the film is whole.
 */
inline bool take_in(Film& film)
{
    if (film.whole) {
        return false;
    }
    for (uint32_t n = 0; n < keep.each_tick && film.next < film.frames; ++n) {
        film.file->update_read_position_for_channel(0, film.next);
        const auto pixels = film.file->get_frame_pixels(film.next);
        if (pixels.empty()) {
            ++film.waited;
            break;
        }
        film.waited = 0;
        Portal::Graphics::get_texture_manager().upload_data(film.passing, pixels.data(), pixels.size());
        film.moments->push_layer(film.passing);
        film.seen.push_back(look_at(pixels, film.before));
        film.before.assign(pixels.begin(), pixels.end());
        film.next += film.step;
    }
    film.whole = film.next >= film.frames || film.waited > keep.patience;
    return film.whole;
}

/**
 * @brief Cut a film where it is stillest, and measure every stretch.
 * @param rate Frames of the sound to a second, which a stretch is counted in, so that a cord can go from one to the other.
 */
inline Chunks cut_up(const Film& film, double rate)
{
    const uint32_t least = keep.shortest * film.rate();
    std::vector<uint32_t> cuts { 0 };
    while (cuts.back() + 2 * least < film.held()) {
        const auto from = film.seen.begin() + cuts.back() + least;
        const auto stillest = std::ranges::min_element(from, from + least, {}, [](const auto& seen) { return seen[0]; });
        cuts.push_back(stillest - film.seen.begin());
    }
    cuts.push_back(film.held());

    Chunks out;
    for (size_t i = 0; i + 1 < cuts.size(); ++i) {
        const uint32_t count = std::max(cuts[i + 1] - cuts[i], 1U);
        Chunk chunk;
        chunk.from = cuts[i] / film.rate() * rate;
        chunk.length = count / film.rate() * rate;
        for (size_t which = 0; which < 4; ++which) {
            double sum = 0.0;
            for (uint32_t m = cuts[i]; m < cuts[i + 1]; ++m) {
                sum += film.seen[m][which];
            }
            chunk.logs[which] = std::log(std::max(sum / count, 1.0e-4));
        }
        chunk.logs[4] = std::log(1.0 * chunk.length);
        out.all.push_back(std::move(chunk));
    }
    rank(out);
    return out;
}

/** @brief What is seen in a stretch once it has been shaped: faster moves more, and lit less is darker. */
inline Values as_shown(const Chunks& chunks, const Chunk& chunk, const Shape& shape)
{
    Values out = chunk.values;
    out[0] = rank_of(chunks, 0, chunk.logs[0] + std::log(shape.speed));
    out[1] = rank_of(chunks, 1, chunk.logs[1] + std::log(shape.level));
    out[4] = rank_of(chunks, 4, chunk.logs[4] + std::log(shape.share / shape.speed));
    return out;
}
