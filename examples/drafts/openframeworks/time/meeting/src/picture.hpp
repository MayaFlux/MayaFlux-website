#pragma once

#include "score.hpp"

#include "MayaFlux/Buffers/Staging/DataWriteProcessor.hpp"

/** @brief What the shader has too. */
constexpr struct {
    int legs { 7 }; ///< that are seen at once
    int ropes { 3 * crowd.count }; ///< in each, with those that were not taken
    float step { 1.0F / 60.0F }; ///< seconds
} ropes;

/**
 * @brief Every voice is a rope from one meeting to the next, and a meeting is a knot.
 *
 * What lies ahead is there as soon as it was found, thin and dark. It fills with what is really
 * said. The knots stay a while, with the ropes that led there.
 */
struct Picture {
    using Paths = std::array<Leg::Path, ropes.ropes>;

    std::shared_ptr<Buffers::VKBuffer> paths;
    std::shared_ptr<Buffers::DataWriteProcessor> writer;
    std::vector<glm::vec4> told;
    std::array<float, crowd.count> loud {};
    std::array<float, ropes.legs> ages {};
    int written {};
    float seconds {}, tied {};

    explicit Picture(const std::shared_ptr<Core::Window>& window)
    {
        const size_t whole = ropes.legs * sizeof(Paths);
        paths = vega.VKBuffer(whole, Buffers::VKBuffer::Usage::HOST_STORAGE,
                    Kakshya::DataModality::UNKNOWN)
            | Graphics;
        writer = create_processor<Buffers::DataWriteProcessor>(paths);
        writer->write_buffer(paths, std::vector<uint8_t>(whole));
        told.resize(3 + 2 * ropes.legs);

        auto wall = vega.mint(StructureConfig::Object {
            .mesh = Kinesis::generate_box(glm::vec3(0.0F), glm::vec3(4.0F, 2.5F, 0.01F)),
            .render = { .target_window = window, .fragment_shader = "ropes.frag" },
        });
        auto drawn = wall->get_render_processor();
        drawn->set_view_transform(Kinesis::look_at_perspective({ 0.0F, 0.0F, 2.0F },
            glm::vec3(0.0F), glm::radians(45.0F), aspect_ratio(window), 0.1F, 10.0F));
        drawn->add_binding("paths", { 1, 0 });
        drawn->add_binding("told", { 1, 1 });
        drawn->bind_buffer("paths", paths);
        drawn->feed("told", [this] { return Kakshya::DataVariant(told); });
    }

    void show(const Rendezvous& on)
    {
        seconds += ropes.step;
        for (int who = 0; who < crowd.count; ++who) {
            const float level = std::min(8.0F * on.voices.air.loud[who], 1.0F);
            loud[who] = Kinesis::damp_asymmetric(loud[who], level, 0.03F, 0.18F, ropes.step);
        }
        std::ranges::fill(told, glm::vec4(0.0F));
        const bool holds = on.voices.held;
        told[0] = { seconds, holds ? 1.0F : 0.0F, tied, 0.0F };
        told[1] = { loud[0], loud[1], loud[2], loud[3] };
        told[2] = { loud[4], 0.0F, 0.0F, 0.0F };

        int seen = 0;
        for (const auto& leg : on.legs | std::views::reverse) {
            if (seen++ == ropes.legs) {
                break;
            }
            const int place = leg.number % ropes.legs;
            if (leg.number > written) {
                write(leg, place);
                written = leg.number;
                ages[place] = 0.0F;
            }
            ages[place] += ropes.step;
            const bool now = &leg == &on.legs.back();
            const float along = on.voices.along() / leg.asked.seconds;
            const bool met = now ? on.voices.met == leg.number : leg.reached >= 1.0F;
            const float state = met ? 2.0F : now ? 1.0F : 3.0F; // 3 is one that never was
            told[3 + 2 * place] = { leg.from, leg.asked.where };
            const float gone = now ? std::min(along, met ? 1.0F : 0.999F) : leg.reached;
            told[4 + 2 * place] = { leg.bend, gone,
                now ? ages[place] : 10.0F + 4.0F * seen, state };
        }
        const bool together = !on.legs.empty() && on.voices.met == on.number && !on.done();
        tied = Kinesis::damp(tied, together ? 1.0F : 0.0F, together ? 0.05F : 0.5F, ropes.step);
    }

private:
    /** @brief The writer makes a byte of every number, so it is given the bytes themselves. */
    void write(const Leg& leg, int place) const
    {
        Paths all {};
        std::ranges::copy(leg.paths, all.begin());
        std::ranges::copy(leg.others, all.begin() + crowd.count);
        std::vector<uint8_t> bytes(sizeof(all));
        std::memcpy(bytes.data(), all.data(), bytes.size());
        writer->write_buffer(paths, bytes, place * bytes.size());
    }
};
