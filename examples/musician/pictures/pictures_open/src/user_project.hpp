#include "MayaFlux/Kinesis/Discrete/Spectral.hpp"
#include "MayaFlux/Kinesis/Discrete/Transform.hpp"
#include "MayaFlux/Kinesis/Vision/PixelOps.hpp"
#include "MayaFlux/MayaFlux.hpp"

void settings()
{
}

void compose()
{
    /** @brief How the picture is read into sound. */
    constexpr struct {
        uint32_t window = 2048;
        uint32_t hop = 1024;
        size_t low = 4;
        size_t high = 370;
        double seconds = 18.0;
    } scan;

    const auto picture = choose_image();
    if (!picture) {
        return;
    }

    const uint32_t w = picture->get_width();
    const uint32_t h = picture->get_height();

    std::vector<float> rgba(picture->get_pixel_data().size());
    std::ranges::transform(picture->get_pixel_data(), rgba.begin(), [](uint8_t b) { return b / 255.0F; });
    const auto gray = Kinesis::Vision::rgba_to_gray(rgba, w, h);
    const auto hsv = Kinesis::Vision::rgba_to_hsv(rgba, w, h);

    const size_t total = static_cast<size_t>(scan.seconds * Config::get_sample_rate());
    const size_t steps = total / scan.hop;
    std::vector<double> sound(total);
    std::vector<double> energy(total);
    std::vector<double> phase(scan.window / 2 + 1);

    for (size_t step = 0; step < steps; ++step) {
        std::vector<std::complex<double>> spectrum(scan.window / 2 + 1);
        for (size_t bin = scan.low; bin <= scan.high; ++bin) {
            const double up = std::log(static_cast<double>(scan.high) / bin) / std::log(static_cast<double>(scan.high) / scan.low);
            const size_t p = static_cast<size_t>(up * (h - 1)) * w + step * w / steps;
            phase[bin] += std::numbers::pi * (bin + 1.2 * (hsv[3 * p] - 0.5));
            spectrum[bin] = std::polar(double(gray[p]) * gray[p], phase[bin]);
        }
        Kinesis::Discrete::accumulate_spectrum(sound, energy, spectrum, step * scan.hop, 1.0, scan.window);
    }
    Kinesis::Discrete::normalise_overlap(sound, energy);

    std::fill_n(sound.begin(), scan.window, 0.0);
    std::fill_n(sound.end() - scan.window, scan.window, 0.0);

    const double loudest = std::ranges::max(sound | std::views::transform([](double v) { return std::abs(v); }));
    Kinesis::Discrete::linear(sound, 0.4 / loudest, 0.0);

    auto stream = make_persistent_shared<Kakshya::DynamicSoundStream>(Config::get_sample_rate(), 2);
    stream->append_frames(sound, 0);
    stream->append_frames(sound, 1);

    make_persistent(create_tap_set_from_stream(stream).tap().on_channels({ 0, 1 }).start());
}
