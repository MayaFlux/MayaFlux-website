#pragma once

#include "MayaFlux/MayaFlux.hpp"

/** How a film is held: every moment of it on the graphics card, small. */
constexpr struct {
    uint32_t width = 640;
    uint32_t height = 360;
    uint32_t moments = 800; ///< A longer film keeps every second or third frame
    double seconds = 40.0;
    uint32_t each_tick = 12; ///< Frames taken in between two pictures
    uint32_t patience = 180; ///< Ticks without a new frame before the film counts as over
} keep;

/** A film with every moment at hand, and how much the picture moved at each. */
struct Film {
    std::shared_ptr<Kakshya::VideoFileContainer> file;
    std::shared_ptr<Buffers::TextureArrayBuffer> moments;
    std::shared_ptr<Core::VKImage> passing;
    std::vector<uint8_t> before;
    std::vector<double> movement; ///< One for each moment held
    uint32_t step { 1 };
    uint32_t frames {};
    uint32_t next {};
    uint32_t waited {};
    bool whole {};

    [[nodiscard]] double rate() const { return file->get_frame_rate() / step; }
    [[nodiscard]] uint32_t held() const { return movement.size(); }

    /** @brief The moment shown at this many seconds. */
    [[nodiscard]] uint32_t moment(double seconds) const
    {
        const uint32_t at = std::max(seconds, 0.0) * rate();
        return std::min(at, std::max(held(), 1U) - 1U);
    }
};

inline std::shared_ptr<Film> open_film(const std::string& path)
{
    auto film = std::make_shared<Film>();
    film->file = get_io_manager()
                     ->load_video(path, { .target_width = keep.width, .target_height = keep.height })
                     .first;
    if (!film->file) {
        return nullptr;
    }

    const uint32_t most = keep.seconds * film->file->get_frame_rate();
    film->frames = std::min<uint32_t>(film->file->get_total_source_frames(), most);
    film->step = (film->frames + keep.moments - 1) / keep.moments;
    film->moments = vega.TextureArrayBuffer(Kakshya::VideoStreamSpec {
                        .width = keep.width,
                        .height = keep.height,
                        .format = Portal::Graphics::ImageFormat::RGBA8,
                        .ring_frames = keep.moments })
        | Graphics;
    film->passing = Portal::Graphics::get_texture_manager().create_2d(keep.width, keep.height);
    return film;
}

/** @brief How much a picture differs from the one before, on a coarse grid. */
inline double moved(std::span<const uint8_t> now, std::span<const uint8_t> before)
{
    if (before.size() != now.size()) {
        return 0.0;
    }
    constexpr size_t stride = 4 * 7;
    double sum = 0.0;
    for (size_t i = 0; i < now.size(); i += stride) {
        sum += std::abs(int { now[i + 1] } - int { before[i + 1] });
    }
    return sum * stride / now.size();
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

        Portal::Graphics::get_texture_manager().upload_data(
            film.passing, pixels.data(), pixels.size());
        film.moments->push_layer(film.passing);
        film.movement.push_back(moved(pixels, film.before));
        film.before.assign(pixels.begin(), pixels.end());
        film.next += film.step;
    }

    film.whole = film.next >= film.frames || film.waited > keep.patience;
    return film.whole;
}
