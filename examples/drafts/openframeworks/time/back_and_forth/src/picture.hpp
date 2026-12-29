#pragma once

#include "ear.hpp"
#include "score.hpp"

#include "MayaFlux/Buffers/Staging/DataWriteProcessor.hpp"

/**
 * @brief The voices against each other, on the sheet they have folded.
 *
 * The newest moment of each voice and the sheet as it lies are sent to the card. The card keeps the
 * moments, compares every one with every one, and lays what comes of it on the sheet.
 */
struct Picture {
    using Moment = std::array<glm::vec4, circle.count>;
    int kept { 1024 }; ///< moments. The shader has this too

    std::shared_ptr<Buffers::VKBuffer> moments, folds;
    std::shared_ptr<Buffers::DataWriteProcessor> writes_moments, writes_folds;
    std::array<glm::vec4, 1 + circle.count> judged {};
    glm::vec2 middle { circle.all[2].home };

    explicit Picture(const std::shared_ptr<Core::Window>& window)
    {
        std::tie(moments, writes_moments) = keep(kept * sizeof(Moment));
        std::tie(folds, writes_folds) = keep(sizeof(Sheet::moved));

        auto wall = vega.mint(StructureConfig::Object {
            .mesh = Kinesis::generate_box(glm::vec3(0.0F), glm::vec3(4.0F, 2.5F, 0.01F)),
            .render = { .target_window = window, .fragment_shader = "sheet.frag" },
        });
        auto drawn = wall->get_render_processor();
        drawn->set_view_transform(Kinesis::look_at_perspective({ 0.0F, 0.0F, 2.0F },
            glm::vec3(0.0F), glm::radians(45.0F), aspect_ratio(window), 0.1F, 10.0F));
        drawn->add_binding("moments", { 1, 0 });
        drawn->add_binding("folds", { 1, 1 });
        drawn->add_binding("judged", { 1, 2 });
        drawn->bind_buffer("moments", moments);
        drawn->bind_buffer("folds", folds);
        drawn->feed("judged", [this] {
            return Kakshya::DataVariant(std::vector<glm::vec4>(judged.begin(), judged.end()));
        });
    }

    void show(const Ear& heard, const Table& on)
    {
        const auto& readers = on.readers;
        glm::vec3 loudest { middle, 0.25F };
        float whole = 0.0F;
        for (const auto& place : readers.places) {
            whole += place.turns / circle.count;
        }
        Moment now;
        for (int who = 0; who < circle.count; ++who) {
            const auto& voice = heard.voices[who];
            const auto& place = readers.places[who];
            const float level = voice.past.back(), opens = place.opens;
            const float hiss = readers.seen[who].hiss;
            now[who] = { voice.seen, hiss, opens, whole };
            if (level > loudest.z) {
                const double x = place.x, y = place.y;
                loudest = { x, y, level };
            }
            judged[1 + who] = { voice.behind, voice.sure, circle.all[who].home };
        }
        // Now is where somebody speaks, and it goes over to the next one slowly.
        middle.x = Kinesis::damp(middle.x, 0.75F * loudest.x, 1.6F, linen.step);
        middle.y = Kinesis::damp(middle.y, 0.75F * loudest.y, 1.6F, linen.step);
        const int newest = heard.moment % kept;
        judged[0] = { newest, 0.0F, middle };
        write(writes_moments, moments, now, newest * sizeof(Moment));
        write(writes_folds, folds, on.sheet.moved, 0);
    }

private:
    using Kept = std::pair<std::shared_ptr<Buffers::VKBuffer>,
        std::shared_ptr<Buffers::DataWriteProcessor>>;

    [[nodiscard]] Kept keep(size_t bytes) const
    {
        auto buffer = vega.VKBuffer(bytes, Buffers::VKBuffer::Usage::HOST_STORAGE,
                          Kakshya::DataModality::UNKNOWN)
            | Graphics;
        auto writer = create_processor<Buffers::DataWriteProcessor>(buffer);
        writer->write_buffer(buffer, std::vector<uint8_t>(bytes));
        return { buffer, writer };
    }

    /** @brief The writer makes a byte of every number, so it is given the bytes themselves. */
    void write(const std::shared_ptr<Buffers::DataWriteProcessor>& writer,
        const std::shared_ptr<Buffers::VKBuffer>& to, const auto& values, size_t offset) const
    {
        std::vector<uint8_t> bytes(sizeof(values));
        std::memcpy(bytes.data(), values.data(), bytes.size());
        writer->write_buffer(to, bytes, offset);
    }
};
