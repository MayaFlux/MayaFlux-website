#include "MayaFlux/Buffers/AudioCompute/AudioContextProcessor.hpp"
#include "MayaFlux/Kinesis/ColorSpace.hpp"
#include "MayaFlux/Kinesis/Discrete/Kernels.hpp"
#include "MayaFlux/Kinesis/Discrete/Series.hpp"
#include "MayaFlux/Kinesis/Discrete/Taper.hpp"
#include "MayaFlux/Kinesis/Vision/ConnectedComponents.hpp"
#include "MayaFlux/Kinesis/Vision/PixelOps.hpp"
#include "MayaFlux/MayaFlux.hpp"
#include "MayaFlux/Yantra/Executors/WordPairExecutionContext.hpp"

struct Patch {
    double area {};
    double x {};
    double y {};
    glm::vec3 colour {};
};

void settings()
{
    Config::get_global_stream_info().buffer_size = 1024;
    Config::get_global_graphics_config().target_frame_rate = 240;
}

void compose()
{
    constexpr bool on_gpu = true;
    const double rate = Config::get_sample_rate();
    constexpr size_t voices = 150;
    constexpr double entrance = 8.0;
    constexpr double longest = 10.5;
    constexpr uint32_t classes = 39;
    constexpr size_t stride = 18;

    const auto picture = choose_image();
    if (!picture) {
        return;
    }

    const uint32_t w = picture->get_width();
    const uint32_t h = picture->get_height();
    const size_t pixels = static_cast<size_t>(w) * h;

    std::vector<float> rgba(picture->get_pixel_data().size());
    std::ranges::transform(picture->get_pixel_data(), rgba.begin(), [](uint8_t b) { return b / 255.0F; });
    const auto hsv = Kinesis::Vision::rgba_to_hsv(rgba, w, h);

    std::vector<uint32_t> kind(pixels);
    for (size_t p = 0; p < pixels; ++p) {
        const auto shade = static_cast<uint32_t>(std::min(hsv[3 * p + 2] * 3.0F, 2.0F));
        kind[p] = hsv[3 * p + 1] < 0.15F
            ? shade
            : 3 + static_cast<uint32_t>(std::min(hsv[3 * p] * 12.0F, 11.0F)) * 3 + shade;
    }

    std::vector<Patch> patches;
    std::vector<float> mask(pixels);
    for (uint32_t k = 0; k < classes; ++k) {
        std::ranges::transform(kind, mask.begin(), [k](uint32_t c) { return c == k ? 1.0F : 0.0F; });
        const auto found = Kinesis::Vision::connected_components(mask, w, h);
        const size_t first = patches.size();
        patches.resize(first + found.count);
        for (size_t p = 0; p < pixels; ++p) {
            if (const uint32_t label = found.label_map[p]) {
                Patch& patch = patches[first + label - 1];
                patch.area += 1.0;
                patch.x += static_cast<double>(p % w);
                patch.y += static_cast<double>(p / w);
                patch.colour += glm::vec3(rgba[4 * p], rgba[4 * p + 1], rgba[4 * p + 2]);
            }
        }
    }
    for (Patch& patch : patches) {
        patch.x /= patch.area * w;
        patch.y /= patch.area * h;
        patch.colour /= static_cast<float>(patch.area);
        patch.area /= static_cast<double>(pixels);
    }

    std::ranges::sort(patches, std::greater {}, &Patch::area);
    std::erase_if(patches, [](const Patch& p) { return p.area < 0.0004; });
    patches.resize(std::min(patches.size(), voices));
    std::ranges::sort(patches, {}, [](const Patch& p) { return Kinesis::rgb_to_hsv(p.colour).x; });

    const auto bits = [](float f) { return std::bit_cast<uint32_t>(f); };
    std::vector<uint32_t> table(patches.size() * stride);
    std::vector<double> power(static_cast<size_t>((entrance + longest) * 10.0) + 1);
    size_t last = 0;

    for (size_t v = 0; v < patches.size(); ++v) {
        const Patch& patch = patches[v];
        const glm::vec3 colour = Kinesis::rgb_to_hsv(patch.colour);
        const double base = 110.0 * std::pow(2.0, 4.0 * (1.0 - patch.y));
        const double beat = 0.4 + 8.0 * colour.x;
        const auto ratios = Kinesis::Discrete::stretched_series(3 + static_cast<size_t>(colour.z * 4.0), 0.25 * colour.y * colour.y, 1.0);

        const size_t start = v * static_cast<size_t>(entrance * rate) / patches.size();
        const size_t length = static_cast<size_t>(std::min(3.0 + 7.0 * std::sqrt(patch.area), longest) * rate);
        const double level = std::pow(patch.area, 0.3);
        const double place = std::clamp(0.5 + 2.0 * (patch.x - 0.5), 0.0, 1.0) * std::numbers::pi / 2.0;
        last = std::max(last, start + length);

        uint32_t* row = &table[v * stride];
        row[0] = static_cast<uint32_t>(start);
        row[1] = static_cast<uint32_t>(length);
        row[2] = bits(static_cast<float>(level * std::cos(place)));
        row[3] = bits(static_cast<float>(level * std::sin(place)));

        double partials = 0.0;
        size_t slot = 4;
        for (size_t k = 0; k < ratios.size() && base * ratios[k] <= 0.45 * rate; ++k) {
            const double spread = beat * (1.0 + 0.3 * k);
            for (const double hz : { base * ratios[k] + spread, base * ratios[k] - spread }) {
                row[slot++] = static_cast<uint32_t>(std::llround(hz / rate * 4294967296.0));
            }
            partials += 1.0 / ((k + 1.0) * (k + 1.0));
        }

        const auto tenth = static_cast<size_t>(rate / 10.0);
        for (size_t at = (start / tenth + 1) * tenth; at < start + length; at += tenth) {
            const double swell = std::pow(std::sin(std::numbers::pi * static_cast<double>(at - start) / static_cast<double>(length)), 2.0);
            power[at / tenth] += level * level * partials * swell * swell;
        }
    }

    const double master = 0.4 / (3.5 * std::sqrt(std::ranges::max(power) / 2.0));

    if (on_gpu) {
        struct Playing {
            uint32_t first;
            uint32_t side;
            uint32_t count;
            uint32_t period;
            float master;
        };

        const auto make_context = [] {
            using Binding = Portal::Graphics::GpuBufferBinding;
            const Binding block { .set = 0, .binding = 0, .direction = Binding::Direction::INPUT, .element_type = Binding::ElementType::VEC2_U32 };
            Binding sound = block;
            sound.binding = 1;
            sound.direction = Binding::Direction::OUTPUT;
            Binding voices = block;
            voices.binding = 2;
            voices.element_type = Binding::ElementType::UINT32;

            return std::make_shared<Yantra::WordPairExecutionContext>(
                Yantra::GpuComputeConfig { .shader_path = "voices.comp", .workgroup_size = { 256, 1, 1 }, .push_constant_size = sizeof(Playing) },
                std::vector<Binding> { block, sound, voices },
                false);
        };

        const auto count = static_cast<uint32_t>(patches.size());
        for (uint32_t side = 0; side < 2; ++side) {
            const auto stage = [=](Yantra::WordPairExecutionContext& context, std::span<const double> samples, uint64_t) {
                const uint64_t block = get_scheduler()->get_sample_clock().current_position() / samples.size();
                context.stage_words(0, samples);
                context.set_output_size(1, samples.size() * sizeof(uint64_t));
                context.set_binding_data(2, table);
                context.push(Playing { static_cast<uint32_t>(block * samples.size()), side, count, static_cast<uint32_t>(last), static_cast<float>(master) });
            };

            auto channel = vega.AudioBuffer(side, Config::get_buffer_size()) | AudioParallel[side];
            channel->set_default_processor(std::make_shared<Buffers::AudioContextProcessor>(make_context, 1, stage));
        }
        return;
    }

    std::vector<double> left(last);
    std::vector<double> right(last);
    for (size_t v = 0; v < patches.size(); ++v) {
        const uint32_t* row = &table[v * stride];
        std::vector<double> steps;
        std::vector<double> scales;
        for (size_t k = 0; k < stride - 4 && row[4 + k] != 0; ++k) {
            steps.push_back(row[4 + k] * 2.0 * std::numbers::pi / 4294967296.0);
            scales.push_back(1.0 / (k / 2 + 1.0));
        }

        auto bank = Kinesis::Discrete::rotor_bank_state(steps, scales);
        std::vector<double> tone(row[1]);
        std::ranges::generate(tone, [&] { return Kinesis::Discrete::rotor_bank({}, bank); });
        Kinesis::Discrete::apply_hann(tone);

        for (size_t n = 0; n < tone.size(); ++n) {
            left[row[0] + n] += tone[n] * std::bit_cast<float>(row[2]) * master;
            right[row[0] + n] += tone[n] * std::bit_cast<float>(row[3]) * master;
        }
    }

    auto stream = make_persistent_shared<Kakshya::DynamicSoundStream>(rate, 2);
    stream->append_frames(left, 0);
    stream->append_frames(right, 1);

    make_persistent(create_tap_set_from_stream(stream).tap().on_channels({ 0, 1 }).start());
}
