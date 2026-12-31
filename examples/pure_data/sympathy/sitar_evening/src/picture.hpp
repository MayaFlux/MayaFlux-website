#pragma once

#include "evening.hpp"

/** @brief Strings over dark wood, a lamp that knows how far it is to sam, and the reed as smoke. */
struct Picture {
    const size_t puffs = 144;

    std::vector<glm::vec4> told = std::vector<glm::vec4>(2 + 14 + puffs);
    std::vector<float> shakes = std::vector<float>(14);
    std::deque<glm::vec2> smoke = std::deque<glm::vec2>(puffs); ///< How high it was, how strong
    float time = 0.0F, puffed = 0.0F, lamp = 0.0F, glow = 0.0F;

    /** @brief How high a pitch is in the picture. The window is 2 high. */
    float high(double pitch) const { return -0.42F + 1.02F * pitch; }
    double pitch(float y) const { return (y + 0.42) / 1.02; }

    void open(std::shared_ptr<Core::Window> window)
    {
        auto room = vega.mint(StructureConfig::Object {
            .mesh = Kinesis::generate_box(glm::vec3(0.0F), glm::vec3(4.0F, 2.5F, 0.01F)),
            .render = { .target_window = window, .fragment_shader = "evening.frag" },
        });
        const auto drawn = room->get_render_processor();
        drawn->set_view_transform(Kinesis::look_at_perspective({ 0.0F, 0.0F, 2.0F },
            glm::vec3(0.0F), glm::radians(45.0F), aspect_ratio(window), 0.1F, 10.0F));
        drawn->add_binding("told", { 1, 0 });
        drawn->feed("told", [this] { return Kakshya::DataVariant(told); });
    }

    void show(Evening& evening, float step)
    {
        time += step;
        const auto& reed = evening.players.reed;
        const double sung = std::log2(reed.pitch / 293.7);
        const float breath = reed.breath > 0.0 ? 1.0F : 0.0F;
        for (puffed += step; puffed > 0.03F; puffed -= 0.03F) {
            smoke.push_front({ high(sung), breath });
            smoke.pop_back();
        }

        // Over the bridge on sam, far from it half way round, and still before there is a round.
        const bool round = evening.part != Evening::Part::Finding;
        const float way = std::fmod(std::max(0.0, evening.place - evening.sam), 16.0) / 16.0;
        const float wants = round ? 0.5F + 0.5F * std::cos(glm::two_pi<float>() * way) : 0.35F;
        lamp += (1.0F - std::exp(-5.0F * step)) * (wants - lamp);
        const float lit = evening.part == Evening::Part::Quiet ? 0.0F : 1.0F;
        glow += (1.0F - std::exp(-0.45F * step)) * (lit - glow);
        evening.hit *= std::exp(-9.0F * step);

        told[0] = { time, lamp, glow, evening.hit };
        told[1] = { high(sung), breath, puffed / 0.03F, 0.0F };
        size_t next = 0;
        const auto lay = [&](const String& string, float y, float kind) {
            const float loud = Kinesis::Discrete::rms(string.sound->get_data(), 1, 512, 512)[0];
            shakes[next] = std::max(loud, shakes[next] * std::exp(-6.0F * step));
            told[2 + next] = { y, shakes[next], kind, next };
            ++next;
        };
        for (const auto* string : evening.players.tones) {
            lay(*string, high(std::log2(string->tuned / 293.7)), 0.0F);
        }
        lay(*evening.players.pulled[0], high(evening.pull), 1.0F);
        lay(*evening.players.drone[0], -0.93F, 2.0F);
        lay(*evening.players.drone[2], -0.985F, 2.0F);
        std::ranges::transform(smoke, told.begin() + 16,
            [](glm::vec2 puff) { return glm::vec4(puff, 0.0F, 0.0F); });
    }
};
