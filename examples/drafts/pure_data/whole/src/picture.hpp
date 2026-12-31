#pragma once

#include "gamelan.hpp"

/** @brief Where a row of keys lies on the floor, seen from above. */
struct Row {
    glm::vec2 first, step, size;
    float kind; ///< 0 a bar, 1 a pot, 2 a hanging gong
    float fades; ///< how soon its light is gone
    size_t count { 6 };

    [[nodiscard]] glm::vec2 place(float key) const { return first + key * step; }
};

/** @brief In the order of Gamelan::all. The window is 3.56 wide and 2 high. */
constexpr std::array<Row, 9> floor_plan { {
    { { -1.42F, -0.26F }, { 0.165F, 0.0F }, { 0.068F, 0.245F }, 0.0F, 0.8F }, // slenthem
    { { 0.58F, -0.26F }, { 0.165F, 0.0F }, { 0.068F, 0.215F }, 0.0F, 1.7F }, // demung
    { { -1.30F, -0.76F }, { 0.130F, 0.0F }, { 0.053F, 0.150F }, 0.0F, 1.7F }, // saron
    { { 0.74F, -0.76F }, { 0.108F, 0.0F }, { 0.043F, 0.115F }, 0.0F, 4.0F }, // peking
    { { -0.375F, -0.70F }, { 0.150F, 0.0F }, { 0.066F, 0.066F }, 1.0F, 1.7F }, // bonang
    { { -1.42F, 0.24F }, { 0.205F, 0.0F }, { 0.090F, 0.090F }, 1.0F, 0.8F }, // kenong
    { { 0.52F, 0.36F }, { 0.205F, 0.0F }, { 0.094F, 0.094F }, 2.0F, 0.8F }, // kempul
    { { 0.0F, -0.36F }, { 0.0F, 0.0F }, { 0.080F, 0.080F }, 1.0F, 4.0F, 1 }, // kethuk
    { { 0.0F, 0.42F }, { 0.0F, 0.0F }, { 0.37F, 0.37F }, 2.0F, 0.35F, 1 }, // the gong
} };

/** @brief One key on the floor. */
struct Key {
    size_t row {}, which {};
    bool operator==(const Key&) const = default;
};

/** @brief The key under a place, if there is one. */
std::optional<Key> key_at(glm::vec2 at)
{
    for (size_t r = 0; r < floor_plan.size(); ++r) {
        const auto& row = floor_plan[r];
        for (size_t k = 0; k < row.count; ++k) {
            const auto off = glm::abs(at - row.place(k)) / row.size;
            if (row.kind == 0.0F ? off.x < 1.0F && off.y < 1.0F : glm::length(off) < 1.0F) {
                return Key { r, k };
            }
        }
    }
    return std::nullopt;
}

/** @brief Bronze in low light. A lamp goes round it, and is over the gong when the gong is due. */
struct Picture {
    std::vector<glm::vec4> told { 1 }; ///< what bronze.frag is told, once a frame
    std::array<std::array<float, 6>, 9> rings {};
    float time {};

    explicit Picture(std::shared_ptr<Core::Window> window)
    {
        auto room = vega.mint(StructureConfig::Object {
            .mesh = Kinesis::generate_box(glm::vec3(0.0F), glm::vec3(4.0F, 2.5F, 0.01F)),
            .render = { .target_window = window, .fragment_shader = "bronze.frag" },
        });
        const auto drawn = room->get_render_processor();
        drawn->set_view_transform(Kinesis::look_at_perspective({ 0.0F, 0.0F, 2.0F },
            glm::vec3(0.0F), glm::radians(45.0F), aspect_ratio(window), 0.1F, 10.0F));
        tell(0.0F, std::nullopt);
        drawn->add_binding("told", { 1, 0 });
        drawn->feed("told", [this] { return Kakshya::DataVariant(told); });
    }

    /** @brief Takes over what was struck since the last frame, and lets the rest fade. */
    void show(Gamelan& of, std::optional<Key> under, float step)
    {
        time += step;
        for (size_t r = 0; r < floor_plan.size(); ++r) {
            const float stays = std::exp(-floor_plan[r].fades * step);
            for (size_t k = 0; k < floor_plan[r].count; ++k) {
                rings[r][k] = std::max(stays * rings[r][k], of.all[r]->shines[k].exchange(0.0F));
            }
        }
        tell(std::fmod(of.lead.place, 16.0) / 16.0, under);
    }

    void tell(float way, std::optional<Key> under)
    {
        std::vector<glm::vec4> next { { way, time, 0.0F, 0.0F } };
        float keys = 0.0F;
        for (size_t r = 0; r < floor_plan.size(); ++r) {
            const auto& row = floor_plan[r];
            for (size_t k = 0; k < row.count; ++k, ++keys) {
                const float shorter = row.kind == 0.0F ? 1.0F - 0.045F * k : 1.0F;
                const float hand = under == Key { r, k } ? 1.0F : 0.0F;
                next.emplace_back(row.place(k), row.size * glm::vec2(1.0F, shorter));
                next.emplace_back(row.kind, rings[r][k], hand, k);
            }
        }
        next[0].z = keys;
        told = std::move(next);
    }
};
