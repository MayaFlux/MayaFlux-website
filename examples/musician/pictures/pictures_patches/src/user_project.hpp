#include "MayaFlux/Kinesis/Discrete/Kernels.hpp"
#include "MayaFlux/Kinesis/Discrete/Series.hpp"
#include "MayaFlux/Kinesis/Discrete/Taper.hpp"
#include "MayaFlux/Kinesis/Discrete/Transform.hpp"
#include "MayaFlux/Kinesis/Vision/ConnectedComponents.hpp"
#include "MayaFlux/Kinesis/Vision/PixelOps.hpp"
#include "MayaFlux/MayaFlux.hpp"

struct Patch {
    double area;
    glm::vec2 at;
    glm::vec3 colour; // hue, saturation, brightness
};

void settings()
{
}

void compose()
{
    const double rate = Config::get_sample_rate();
    constexpr double entrance = 8.0;
    constexpr double longest = 10.5;

    const auto picture = choose_image();
    if (!picture) {
        return;
    }

    const uint32_t w = picture->get_width();
    const uint32_t h = picture->get_height();

    std::vector<float> rgba(picture->get_pixel_data().size());
    std::ranges::transform(picture->get_pixel_data(), rgba.begin(), [](uint8_t b) { return b / 255.0F; });
    const auto hsv = Kinesis::Vision::rgba_to_hsv(rgba, w, h);

    // Three greys, then twelve hues in three brightnesses each: 39 kinds of pixel.
    std::vector<uint32_t> kind(static_cast<size_t>(w) * h);
    for (size_t p = 0; p < kind.size(); ++p) {
        const auto shade = static_cast<uint32_t>(std::min(hsv[3 * p + 2] * 3.0F, 2.0F));
        kind[p] = hsv[3 * p + 1] < 0.15F ? shade : 3 + static_cast<uint32_t>(std::min(hsv[3 * p] * 12.0F, 11.0F)) * 3 + shade;
    }

    // Every connected stretch of one kind is a patch.
    std::vector<Patch> patches;
    std::vector<float> mask(kind.size());
    for (uint32_t k = 0; k < 39; ++k) {
        std::ranges::transform(kind, mask.begin(), [k](uint32_t c) { return c == k ? 1.0F : 0.0F; });
        const auto found = Kinesis::Vision::connected_components(mask, w, h);
        std::vector<double> area(found.count + 1);
        for (const uint32_t label : found.label_map) {
            area[label] += 1.0 / static_cast<double>(mask.size());
        }
        const uint32_t hue = k < 3 ? 0 : (k - 3) / 3;
        const glm::vec3 colour { (hue + 0.5F) / 12.0F, k < 3 ? 0.0F : 0.6F, (k % 3 + 0.5F) / 3.0F };
        for (uint32_t label = 1; label <= found.count; ++label) {
            const auto& box = found.boxes[label - 1];
            patches.push_back({ area[label], (box.min + box.max) / 2.0F, colour });
        }
    }

    // The biggest hundred and fifty enter in order of hue.
    std::ranges::sort(patches, std::greater {}, &Patch::area);
    std::erase_if(patches, [](const Patch& p) { return p.area < 0.0004; });
    patches.resize(std::min<size_t>(patches.size(), 150));
    std::ranges::sort(patches, {}, [](const Patch& p) { return p.colour.x; });

    std::vector<double> left(static_cast<size_t>((entrance + longest) * rate));
    std::vector<double> right(left.size());

    for (size_t v = 0; v < patches.size(); ++v) {
        const auto& [area, at, colour] = patches[v];
        const double base = 110.0 * std::pow(2.0, 4.0 * (1.0 - at.y));
        const double beat = 0.4 + 8.0 * colour.x;
        const auto ratios = Kinesis::Discrete::stretched_series(3 + static_cast<size_t>(colour.z * 4.0), 0.25 * colour.y * colour.y, 1.0);

        // Each partial is a pair, detuned by the hue, which is where the beating comes from.
        std::vector<double> steps;
        std::vector<double> weights;
        for (size_t k = 0; k < ratios.size() && base * ratios[k] <= 0.45 * rate; ++k) {
            const double spread = beat * (1.0 + 0.3 * k);
            for (const double hz : { base * ratios[k] + spread, base * ratios[k] - spread }) {
                steps.push_back(2.0 * std::numbers::pi * hz / rate);
                weights.push_back(1.0 / (k + 1.0));
            }
        }

        auto bank = Kinesis::Discrete::rotor_bank_state(steps, weights);
        std::vector<double> tone(static_cast<size_t>(std::min(3.0 + 7.0 * std::sqrt(area), longest) * rate));
        std::ranges::generate(tone, [&] { return Kinesis::Discrete::rotor_bank({}, bank); });
        Kinesis::Discrete::apply_hann(tone);

        const double place = std::clamp(0.5 + 2.0 * (at.x - 0.5), 0.0, 1.0) * std::numbers::pi / 2.0;
        const size_t start = v * static_cast<size_t>(entrance * rate) / patches.size();
        for (size_t n = 0; n < tone.size(); ++n) {
            left[start + n] += tone[n] * std::pow(area, 0.3) * std::cos(place);
            right[start + n] += tone[n] * std::pow(area, 0.3) * std::sin(place);
        }
    }

    const double loudest = std::max(std::ranges::max(left), std::ranges::max(right));
    Kinesis::Discrete::linear(left, 0.5 / loudest, 0.0);
    Kinesis::Discrete::linear(right, 0.5 / loudest, 0.0);

    auto stream = make_persistent_shared<Kakshya::DynamicSoundStream>(rate, 2);
    stream->append_frames(left, 0);
    stream->append_frames(right, 1);

    make_persistent(create_tap_set_from_stream(stream).tap().on_channels({ 0, 1 }).start());
}
