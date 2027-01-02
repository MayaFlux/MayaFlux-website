#pragma once

#include "MayaFlux/MayaFlux.hpp"
#include <complex>
#include "fall.hpp"
#include "hand.hpp"

// One mark, grown in crystal. Break it with the right button. Draw another with the left.

constexpr struct {
    int stones = 220;
    int pieces = 14; ///< what one of them breaks into
    uint32_t a_second = 30;
    float size = 2.1F; ///< how large the mark stands
    float breaks = 1.2F; ///< how hard it has to land to break
    float angle = 0.70F;
} grown;

/** @brief One of the stones on the stroke. */
struct Stone {
    uint32_t body; ///< itself, and its pieces right after it
    uint32_t pieces;
    float along; ///< how far along the stroke
    float large;
    glm::vec2 leans; ///< round the stroke, and about itself
};

/** @brief Every stone and every piece, where they are, and where you look from. */
struct Crystals {
    std::vector<Stone> stones;
    std::vector<Body> bodies;
    std::vector<glm::vec3> within; ///< where a piece sits in its stone
    std::vector<Kakshya::MeshVertex> corners;
    std::vector<uint32_t> triangles;
    std::vector<glm::vec4> cuts; ///< for the light inside: where each body has its faces, and the faces
    std::vector<glm::vec4> places; ///< for the card: where each body is, how large, and how it is turned
    float foot = 0.0F; ///< which part of the stroke stands on the floor
    float now = 0.0F;
    float in = 0.0F;
    bool led = true;

    Crystals()
    {
        std::vector<glm::vec4> faces;
        const auto add = [&](Solid solid, int stone) {
            Body b;
            within.push_back(solid.centre());
            cuts.emplace_back(faces.size(), solid.cuts.size(), stone, within.size());
            for (size_t f = 0; f < solid.faces.size(); ++f) {
                const auto& face = solid.faces[f];
                const uint32_t from = corners.size();
                for (const auto& p : face) {
                    corners.push_back({ .position = p, .weight = float(bodies.size()),
                        .normal = solid.cuts[f].normal });
                    b.corners.push_back(p);
                    b.round += glm::length(p);
                }
                for (uint32_t n = 2; n < face.size(); ++n)
                    triangles.insert(triangles.end(), { from, from + n - 1, from + n });
                faces.emplace_back(solid.cuts[f].normal, solid.cuts[f].far);
            }
            b.round *= 0.75F / b.corners.size();
            bodies.push_back(std::move(b));
        };
        for (int k = 0; k < grown.stones; ++k) {
            auto whole = crystal();
            whole.centre();
            const auto pieces = broken(whole, grown.pieces);
            stones.push_back({ .body = uint32_t(bodies.size()), .pieces = uint32_t(pieces.size()),
                .along = (k + 0.5F) / grown.stones, .large = any(0.75F, 1.3F),
                .leans = { 2.39996F * k + any(-0.3F, 0.3F), any(0.0F, 6.28F) } });
            add(whole, k);
            for (const auto& piece : pieces)
                add(piece, k);
        }
        for (auto& c : cuts)
            c.x += bodies.size();
        cuts.insert(cuts.end(), faces.begin(), faces.end());
        places.resize(bodies.size() * 2);
    }

    void begin(bool made_one)
    {
        now = made_one ? 2.7F : 0.0F;
        in = 0.0F;
        led = true;
        for (auto& b : bodies) {
            b.free = false;
            b.size = b.waits = b.still = 0.0F;
            b.goes = b.spins = glm::vec3(0.0F);
        }
    }

    void walk(float steps)
    {
        led = false;
        in = std::clamp(in + steps, 0.0F, 1.0F);
    }

    [[nodiscard]] glm::vec3 sees() const { return { 0.0F, glm::mix(0.92F, 0.16F, in), 0.0F }; }

    [[nodiscard]] glm::vec3 eye() const
    {
        const float round = 0.13F * std::max(now - 3.0F, 0.0F);
        const float away = glm::mix(3.7F, 1.55F, in);
        return { away * std::sin(round), glm::mix(1.25F, 0.58F, in), away * std::cos(round) };
    }

    [[nodiscard]] Kinesis::ViewTransform view(float aspect) const
    {
        return Kinesis::look_at_perspective(eye(), sees(), grown.angle, aspect, 0.05F, 30.0F);
    }

    /** @brief The stones that still stand take their places on the stroke. */
    void grow(const Hand& hand)
    {
        const auto drawn = hand.down && hand.went.size() > 3 ? stroke_of(hand.went) : hand.stroke;
        const auto& line = drawn.line;
        const auto lowest = std::ranges::min_element(line, {}, [](const Moment& m) { return m.at.y; });
        foot = float(lowest - line.begin()) / line.size();

        const float reach = 3.7F * std::tan(grown.angle * 0.5F);
        const float stands = hand.down ? 0.0F : hand.yours ? glm::smoothstep(2.7F, 3.5F, now) : 1.0F;
        const float size = glm::mix(drawn.drawn_size * reach, grown.size, stands);
        const float there = hand.down || hand.yours ? 2.0F : 1.15F * glm::smoothstep(0.5F, 3.0F, now);
        const auto place = [&](float t) {
            const auto& m = line[std::clamp(int(t * line.size()), 0, int(line.size()) - 1)];
            const auto under_hand = m.at * size + drawn.drawn_at * reach + glm::vec2(0.0F, 0.92F);
            const auto standing = (m.at - glm::vec2(0.0F, lowest->at.y)) * size;
            return glm::vec4(glm::mix(under_hand, standing, stands), 0.0F, m.wide * size);
        };
        for (const auto& stone : stones) {
            auto& b = bodies[stone.body];
            if (b.free || b.waits > 0.0F || (b.size == 0.0F && bodies[stone.body + 1].free))
                continue;
            const auto here = place(stone.along);
            const auto goes = place(stone.along + 0.02F) - place(stone.along - 0.02F);
            const auto on = glm::normalize(glm::vec3(goes.x, goes.y, 0.0F) + 1e-5F);
            const auto out = glm::vec3(-on.y, on.x, 0.0F) * std::cos(stone.leans.x)
                + glm::vec3(0.0F, 0.0F, std::sin(stone.leans.x));
            const auto way = glm::normalize(out + 0.45F * on + glm::vec3(0.0F, 0.2F, 0.0F));
            b.size = (0.13F + 2.9F * here.w) * stone.large
                * glm::smoothstep(0.0F, 0.15F, there - stone.along);
            b.at = glm::vec3(here) + way * b.size * 0.30F;
            const glm::vec3 up { 0.0F, 1.0F, 0.0F };
            b.turned = glm::quat(up, way) * glm::angleAxis(stone.leans.y, up);
        }
    }

    /** @brief A stone becomes its pieces, where it is and as it goes. */
    void shatter(const Stone& stone, float how)
    {
        auto& whole = bodies[stone.body];
        for (uint32_t n = stone.body + 1; n <= stone.body + stone.pieces; ++n) {
            auto& b = bodies[n];
            const auto arm = whole.turned * within[n] * whole.size;
            b.at = whole.at + arm;
            b.turned = whole.turned;
            b.size = whole.size;
            b.goes = whole.goes + glm::cross(whole.spins, arm)
                + glm::normalize(arm + 1e-5F) * how * any(0.3F, 1.0F);
            b.spins = { any(-6, 6), any(-6, 6), any(-6, 6) };
            b.free = true;
            b.still = 0.0F;
        }
        whole.size = 0.0F;
        whole.free = false;
    }

    /** @brief Strikes what you point at. Everything that it held up comes down. */
    void strike(glm::vec3 from, glm::vec3 way)
    {
        const Stone* hit = nullptr;
        float nearest = 1e9F;
        for (const auto& stone : stones) {
            const auto& b = bodies[stone.body];
            const auto gap = b.at - from;
            const float away = glm::dot(gap, way);
            const float off = glm::length(gap - way * away);
            if (b.size > 0.0F && !b.free && away < nearest && off < b.size * 0.3F) {
                nearest = away;
                hit = &stone;
            }
        }
        if (!hit)
            return;
        const auto at = bodies[hit->body].at;
        const bool above = hit->along > foot;
        for (const auto& stone : stones) {
            auto& b = bodies[stone.body];
            if (b.size <= 0.0F || b.free || b.waits > 0.0F)
                continue;
            if (glm::distance(b.at, at) < 0.20F) {
                b.goes = way * 0.8F;
                shatter(stone, 0.9F);
            } else if (above ? stone.along > hit->along : stone.along < hit->along) {
                const float further = std::abs(stone.along - hit->along);
                b.waits = 0.05F + 0.55F * further + any(0.0F, 0.06F);
                b.spins = { any(-1, 1), any(-1, 1), any(-1, 1) };
            }
        }
    }

    void go_on(const Hand& hand, float seconds)
    {
        if (!hand.down)
            now += seconds;
        if (led)
            in = glm::smoothstep(11.5F, 16.0F, now) - glm::smoothstep(17.5F, 20.0F, now)
                + glm::smoothstep(24.0F, 29.0F, now);
        grow(hand);
        fall(bodies, seconds);
        for (const auto& stone : stones)
            if (bodies[stone.body].free && bodies[stone.body].hit > grown.breaks)
                shatter(stone, 0.35F * bodies[stone.body].hit);
        for (size_t n = 0; n < bodies.size(); ++n) {
            const auto& b = bodies[n];
            places[2 * n] = glm::vec4(b.at, b.size);
            places[2 * n + 1] = { b.turned.x, b.turned.y, b.turned.z, b.turned.w };
        }
    }
};

void settings()
{
    Config::get_global_graphics_config().target_frame_rate = grown.a_second;
}

void compose()
{
    auto window = create_window({ .title = "One mark: cut stone", .width = 1600, .height = 900 });
    window->show();

    auto& hand = make_persistent<Hand>();
    auto& crystals = make_persistent<Crystals>();
    crystals.go_on(hand, 0.0F);

    // The room, then the light that falls through the stones onto the floor, and then the stones.
    const std::vector<Kakshya::MeshVertex> wide { { { -1, -1, 0 } }, { { 3, -1, 0 } }, { { -1, 3, 0 } } };
    const std::vector<uint32_t> one { 0, 1, 2 };
    const auto all = Kakshya::MeshData::from_vertices(wide, one);
    const auto stones = Kakshya::MeshData::from_vertices(crystals.corners, crystals.triangles);
    const auto draw = [&](const std::string& name, const auto& mesh, int64_t order) {
        auto drawn = vega.mint(StructureConfig::Object {
            .mesh = mesh,
            .render = { .target_window = window, .vertex_shader = name + ".vert.spv",
                .fragment_shader = name + ".frag.spv", .draw_priority = order },
        });
        auto render = drawn->get_render_processor();
        render->add_binding("places", { 1, 0 });
        render->feed("places", [&crystals] { return Kakshya::DataVariant(crystals.places); });
        render->add_binding("cuts", { 1, 1 });
        render->feed("cuts", [&crystals] { return Kakshya::DataVariant(crystals.cuts); });
        render->set_view_transform_source(
            [&crystals, window] { return crystals.view(aspect_ratio(window)); }, true,
            Portal::Graphics::CullMode::NONE);
        return render;
    };
    draw("room", all, 0)->disable_depth_test();
    auto cast = draw("cast", stones, 1);
    Portal::Graphics::BlendAttachmentConfig through;
    through.blend_enable = true;
    through.src_color_factor = Portal::Graphics::BlendFactor::DST_COLOR;
    through.dst_color_factor = Portal::Graphics::BlendFactor::ZERO;
    cast->set_blend_attachment(through);
    cast->disable_depth_test();
    draw("glass", stones, 2);

    schedule_metro(1.0 / 60.0, [&hand, &crystals] {
        hand.go_on(1.0F / grown.a_second);
        crystals.go_on(hand, 1.0F / grown.a_second); }, "crystals", Vruta::ProcessingToken::FRAME_ACCURATE);

    listen(hand, window, [&crystals](bool made_one) { crystals.begin(made_one); });
    on_mouse_pressed(window, IO::MouseButtons::Right, [&crystals, window](double x, double y) {
        const auto& size = window->get_state();
        const auto ray = Kinesis::screen_to_ray(
            x, y, size.current_width, size.current_height, crystals.view(aspect_ratio(window)));
        crystals.strike(crystals.eye(), ray.direction); });
    on_scroll(window, [&crystals](double, double y) { crystals.walk(0.03F * y); });
}
