#pragma once

#include "hand.hpp"

#include "MayaFlux/Buffers/Staging/DataWriteProcessor.hpp"

/**
 * @brief The canvas. Every syllable is one dab of paint, and what is being said is wet.
 *
 * The dabs are sent in the order they were painted, and the card lays one over the other.
 */
struct Picture {
    /** @brief What the card is told of a dab. */
    struct Told {
        glm::vec4 is; ///< whose, how wide where it ends, where in its line it begins, how wet
        glm::vec4 round; ///< a circle that all of it is in, and how far it is worn
        glm::vec4 joins; ///< how wide where it begins, and whether a stroke goes on at either end
        std::array<glm::vec2, painting.points> path;
    };
    using All = std::array<Told, painting.voices * painting.words>;

    std::shared_ptr<Buffers::VKBuffer> dabs;
    std::shared_ptr<Buffers::DataWriteProcessor> writer;
    std::array<std::array<float, painting.words>, painting.voices> wet {};
    std::vector<glm::vec4> now;

    explicit Picture(const std::shared_ptr<Core::Window>& window)
        : now(2)
    {
        dabs = vega.VKBuffer(sizeof(All), Buffers::VKBuffer::Usage::HOST_STORAGE,
                   Kakshya::DataModality::UNKNOWN)
            | Graphics;
        writer = create_processor<Buffers::DataWriteProcessor>(dabs);
        writer->write_buffer(dabs, std::vector<uint8_t>(sizeof(All)));

        auto wall = vega.mint(StructureConfig::Object {
            .mesh = Kinesis::generate_box(glm::vec3(0.0F), glm::vec3(4.0F, 2.5F, 0.01F)),
            .render = { .target_window = window, .fragment_shader = "canvas.frag" },
        });
        auto drawn = wall->get_render_processor();
        drawn->set_view_transform(Kinesis::look_at_perspective({ 0.0F, 0.0F, 2.0F },
            glm::vec3(0.0F), glm::radians(45.0F), aspect_ratio(window), 0.1F, 10.0F));
        drawn->add_binding("dabs", { 1, 0 });
        drawn->add_binding("now", { 1, 1 });
        drawn->bind_buffer("dabs", dabs);
        drawn->feed("now", [this] { return Kakshya::DataVariant(now); });
    }

    void show(const Hand& hand, float step)
    {
        const auto& on = hand.on;
        std::vector<std::pair<int, int>> order;
        for (int who = 0; who < painting.voices; ++who) {
            for (int at = 0; at < painting.words; ++at) {
                order.emplace_back(who, at);
            }
        }
        std::ranges::stable_sort(order, {}, [&on](const auto& of) {
            return on.canvas.lines[of.first][of.second].order;
        });

        All all {};
        for (size_t i = 0; i < order.size(); ++i) {
            const auto [who, at] = order[i];
            const auto& dab = on.canvas.lines[who][at];
            const bool said = on.at[who] == at;
            const float loud = said ? std::min(9.0F * on.air.loud[who], 1.0F) : 0.0F;
            wet[who][at] = Kinesis::damp_asymmetric(wet[who][at], loud, 0.03F, 0.9F, step);
            glm::vec2 middle(0.0F);
            for (const auto& point : dab.path) {
                middle += point / (1.0F * painting.points);
            }
            float far = 0.0F;
            for (const auto& point : dab.path) {
                far = std::max(far, glm::distance(point, middle));
            }
            const float times = on.canvas.said[who][at].times;
            const float worn = dab.painted ? times / brush.lasts : 0.30F;
            // A stroke goes on through its syllables, so where two of them join they are as wide.
            const auto& line = on.canvas.lines[who];
            const auto& before = line[(at + painting.words - 1) % painting.words];
            const auto& after = line[(at + 1) % painting.words];
            const bool from = joined(before, dab), to = joined(dab, after);
            const float begins = from ? glm::mix(before.width, dab.width, 0.5F) : dab.width;
            const float ends = to ? glm::mix(after.width, dab.width, 0.5F) : dab.width;
            const float widest = std::max({ begins, ends, dab.width });
            float starts = 0.31F * at;
            for (int i = at; i > 0 && joined(line[i - 1], line[i]); --i) {
                starts += length(line[i - 1]) - 0.31F; // so that the bristles go on too
            }
            all[i] = { .is = { who, ends, starts, wet[who][at] },
                .round = { middle, far + widest * 1.5F, worn },
                .joins = { begins, from ? 1.0F : 0.0F, to ? 1.0F : 0.0F, 0.0F }, .path = dab.path };
        }
        now[0] = { hand.at, hand.down ? 1.0F : 0.0F, hand.who };
        // The writer makes a byte of every number, so it is given the bytes themselves.
        std::vector<uint8_t> bytes(sizeof(all));
        std::memcpy(bytes.data(), all.data(), bytes.size());
        writer->write_buffer(dabs, bytes, 0);
    }

private:
    [[nodiscard]] bool joined(const Dab& one, const Dab& next) const
    {
        return glm::distance(one.path.back(), next.path.front()) < 0.03F;
    }

    [[nodiscard]] float length(const Dab& dab) const
    {
        float goes = 0.0F;
        for (int i = 1; i < painting.points; ++i) {
            goes += glm::distance(dab.path[i - 1], dab.path[i]);
        }
        return goes;
    }
};
