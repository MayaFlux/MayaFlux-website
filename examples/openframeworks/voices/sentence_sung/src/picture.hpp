#pragma once

#include "choir.hpp"

#include "MayaFlux/Buffers/Staging/DataWriteProcessor.hpp"

/** @brief How the strands are drawn. The shader has the first two as well. */
constexpr struct {
    int singers { voices.count };
    int kept { 1024 }; ///< moments
    float rate { 60.0F }; ///< moments a second
    float loud { 9.0F };
} strands;

/**
 * @brief What is sung, as strands. Up is height, and time goes away from whoever sings it.
 *
 * Sixty times a second the newest pitch, loudness and hiss of each singer go to the card, which
 * keeps the last seconds and draws the overtones.
 */
struct Picture {
    using Moment = std::array<glm::vec4, strands.singers>;

    std::shared_ptr<Buffers::VKBuffer> moments;
    std::shared_ptr<Buffers::DataWriteProcessor> writer;
    Moment eased {};
    Moment stands {}; ///< where each of them is, more slowly than they are heard to go
    glm::vec4 now {};
    int count {};

    explicit Picture(const std::shared_ptr<Core::Window>& window)
    {
        const size_t whole = strands.kept * sizeof(Moment);
        moments = vega.VKBuffer(whole, Buffers::VKBuffer::Usage::HOST_STORAGE,
                      Kakshya::DataModality::UNKNOWN)
            | Graphics;
        writer = create_processor<Buffers::DataWriteProcessor>(moments);
        writer->write_buffer(moments, std::vector<uint8_t>(whole));

        auto wall = vega.mint(StructureConfig::Object {
            .mesh = Kinesis::generate_box(glm::vec3(0.0F), glm::vec3(4.0F, 2.5F, 0.01F)),
            .render = { .target_window = window, .fragment_shader = "strands.frag" },
        });
        auto drawn = wall->get_render_processor();
        drawn->set_view_transform(Kinesis::look_at_perspective({ 0.0F, 0.0F, 2.0F },
            glm::vec3(0.0F), glm::radians(45.0F), aspect_ratio(window), 0.1F, 10.0F));
        drawn->add_binding("moments", { 1, 0 });
        drawn->add_binding("now", { 1, 1 });
        drawn->bind_buffer("moments", moments);
        drawn->feed("now", [this] {
            std::vector<glm::vec4> all { now };
            all.append_range(stands);
            return Kakshya::DataVariant(std::move(all));
        });
    }

    void show(const Choir& choir, bool listens)
    {
        const float step = 1.0F / strands.rate;
        for (int who = 0; who < voices.count; ++who) {
            const auto& heard = choir.seen[who];
            const auto& place = choir.air.places[who];
            const float pitch = heard.pitch;
            const float sure = Kinesis::smoothstep(0.45F, 0.8F, heard.sure.load());
            auto& own = eased[who];
            own.x = Kinesis::damp(own.x, std::min(strands.loud * heard.loud, 1.2F), 0.028F, step);
            own.y = own.y > 1.0F ? glm::mix(own.y, pitch, 0.15F + 0.35F * sure) : pitch;
            own.z = Kinesis::damp(own.z, sure, 0.033F, step);
            own.w = heard.hiss;
            const double to = place.side, far = place.far;
            stands[who] = glm::mix(stands[who], glm::vec4(to, far, 0.0F, 0.0F), 0.025F);
        }
        count = (count + 1) % strands.kept;
        // The writer makes a byte of every number, so it is given the bytes themselves.
        std::vector<uint8_t> bytes(sizeof(Moment));
        std::memcpy(bytes.data(), eased.data(), bytes.size());
        writer->write_buffer(moments, bytes, count * bytes.size());
        const float seconds = now.w + step;
        now = { count, choir.held ? 1.0F : 0.0F, listens ? 1.0F : 0.0F, seconds };
    }
};
