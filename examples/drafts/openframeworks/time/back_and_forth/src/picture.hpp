#pragma once

#include "fold.hpp"

#include "MayaFlux/Buffers/Staging/DataWriteProcessor.hpp"

/** write_buffer makes a byte of every number it is given, so it is given the bytes themselves. */
inline std::vector<uint8_t> bytes_of(std::span<const glm::vec4> values)
{
    std::vector<uint8_t> bytes(values.size_bytes());
    std::memcpy(bytes.data(), values.data(), bytes.size());
    return bytes;
}

/**
 * @brief The last seconds against themselves. Across is time, and up is time as well.
 *
 * Only the newest moment is sent. The card keeps the others, and compares every one with every one.
 */
struct Picture {
    std::shared_ptr<Buffers::VKBuffer> moments;
    std::shared_ptr<Buffers::DataWriteProcessor> writer;
    std::array<glm::vec4, 1 + crowd.voices> judged {};

    explicit Picture(const std::shared_ptr<Core::Window>& window)
    {
        const size_t moment = crowd.voices * sizeof(glm::vec4);
        moments = vega.VKBuffer(ear.moments * moment, Buffers::VKBuffer::Usage::HOST_STORAGE,
                      Kakshya::DataModality::UNKNOWN)
            | Graphics;
        writer = create_processor<Buffers::DataWriteProcessor>(moments);
        writer->write_buffer(moments, std::vector<uint8_t>(ear.moments * moment));

        auto wall = vega.mint(StructureConfig::Object {
            .mesh = Kinesis::generate_box(glm::vec3(0.0F), glm::vec3(4.0F, 2.5F, 0.01F)),
            .render = { .target_window = window, .fragment_shader = "moments.frag" },
        });
        auto drawn = wall->get_render_processor();
        drawn->set_view_transform(Kinesis::look_at_perspective({ 0.0F, 0.0F, 2.0F },
            glm::vec3(0.0F), glm::radians(45.0F), aspect_ratio(window), 0.1F, 10.0F));
        drawn->add_binding("moments", { 1, 0 });
        drawn->add_binding("judged", { 1, 1 });
        drawn->bind_buffer("moments", moments);
        drawn->feed("judged", [this] {
            return Kakshya::DataVariant(std::vector<glm::vec4>(judged.begin(), judged.end()));
        });
    }

    void show(const Ear& heard, const Fold& felt, std::span<const std::atomic<double>> hiss)
    {
        const int place = heard.moment % ear.moments;
        std::array<glm::vec4, crowd.voices> now;
        float whole = 0.0F;
        for (const auto& own : felt.all) {
            whole += std::tanh(own.felt) / crowd.voices;
        }
        for (int i = 0; i < crowd.voices; ++i) {
            const auto& voice = heard.voices[i];
            now[i] = { voice.past.back(), hiss[i].load(), std::tanh(felt.all[i].felt), whole };
        }
        const auto newest = bytes_of(now);
        writer->write_buffer(moments, newest, place * newest.size());

        judged[0] = glm::vec4(place, heard.together, heard.moment, 0.0F);
        for (int i = 0; i < crowd.voices; ++i) {
            // It makes up its mind five times a second, and the picture moves there without a jump.
            const glm::vec4 found(heard.voices[i].behind, heard.voices[i].sure, 0.0F, 0.0F);
            judged[1 + i] = glm::mix(judged[1 + i], found, 0.1F);
        }
    }
};
