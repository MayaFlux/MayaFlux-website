#pragma once

#include "world.hpp"

/** The window shows the room and nothing else. */
constexpr struct {
    float wide = room.wide, high = room.high;
} page;

/** A picture made here, in memory: red, green, blue and how solid each point is. */
struct Picture {
    int wide, high;
    std::vector<uint8_t> pixels;

    Picture(int w, int h, const std::function<glm::vec4(glm::vec2)>& paint)
        : wide(w)
        , high(h)
    {
        for (int i = 0; i < w * h; ++i) {
            const glm::vec4 c = glm::clamp(paint({ i % w + 0.5F, h - i / w - 0.5F }), 0.0F, 1.0F);
            for (const float part : { c.r, c.g, c.b, c.a }) {
                pixels.push_back(255.0F * part);
            }
        }
    }
};

/** How far a point is from a rounded stroke between two others. */
inline float stroke(glm::vec2 p, glm::vec2 a, glm::vec2 b, float thick)
{
    const glm::vec2 along = b - a;
    const float t = glm::clamp(glm::dot(p - a, along) / glm::dot(along, along), 0.0F, 1.0F);
    return glm::distance(p, a + t * along) - thick;
}

/** The size of a drawing of the figure, in the units of the room, and how far up its feet are. */
constexpr struct {
    float wide = 2.4F, high = 2.8F, feet = 0.2F;
    float points = 120.0F; ///< to a unit
    int walk = 24; ///< drawings in two steps
} sheet;

/**
 * @brief One drawing of the figure, cut out of paper.
 * @param step where it is in its walk, from 0 to 1
 * @param startled whether its arms are in the air
 * @param number makes each drawing a little different, as a hand would
 * @param coat and wool, what it wears
 */
inline Picture draw_figure(float step, bool startled, int number,
    const glm::vec3& coat = { 0.88F, 0.38F, 0.22F },
    const glm::vec3& wool = { 0.25F, 0.58F, 0.64F })
{
    const glm::vec3 paper(0.93F, 0.90F, 0.83F), ink(0.17F, 0.19F, 0.30F);
    const float turn = glm::two_pi<float>() * step, bob = 0.05F * std::abs(std::sin(turn));
    const glm::vec2 hip(0.0F, 0.62F + bob), neck(0.06F, 1.30F + bob), head(0.12F, 1.66F + bob);

    std::array<glm::vec2, 2> foot, knee, hand;
    for (int i = 0; i < 2; ++i) {
        const float swing = i == 0 ? std::sin(turn) : -std::sin(turn);
        const float lift = i == 0 ? std::cos(turn) : -std::cos(turn);
        foot[i] = { 0.32F * swing, 0.16F * std::max(lift, 0.0F) };
        knee[i] = 0.5F * (foot[i] + hip) + glm::vec2(0.10F, 0.0F);
        hand[i] = startled ? glm::vec2(i == 0 ? -0.45F : 0.55F, 1.9F)
                           : glm::vec2(-0.34F * swing, 0.78F + bob);
    }

    const int w = sheet.wide * sheet.points, h = sheet.high * sheet.points;
    return Picture(w, h, [&](glm::vec2 point) {
        glm::vec2 p = point / sheet.points - glm::vec2(0.5F * sheet.wide, sheet.feet);
        p += 0.008F * glm::sin(glm::vec2(11.0F * p.y + 2.3F * number, 13.0F * p.x + 1.9F * number));

        float legs = 9.0F, arms = 9.0F;
        for (int i = 0; i < 2; ++i) {
            const glm::vec2 toe = foot[i] + glm::vec2(0.13F, 0.0F);
            legs = std::min({ legs, stroke(p, hip, knee[i], 0.075F),
                stroke(p, knee[i], foot[i], 0.06F), stroke(p, foot[i], toe, 0.055F) });
            arms = std::min(arms, stroke(p, neck - glm::vec2(0.02F, 0.12F), hand[i], 0.06F));
        }
        const float up = glm::clamp((p.y - hip.y + 0.1F) / 0.78F, 0.0F, 1.0F);
        const float body = std::max(std::abs(p.x - 0.06F * up) - glm::mix(0.33F, 0.13F, up),
            std::abs(p.y - bob - 0.91F) - 0.40F);
        const float face = glm::distance(p, head) - 0.25F;
        const glm::vec2 knot = neck + glm::vec2(-0.10F, 0.08F);
        const glm::vec2 end = knot + glm::vec2(-0.48F, 0.02F + 0.10F * std::sin(1.7F * number));
        const float scarf = std::min(
            stroke(p, knot, knot + glm::vec2(0.24F, 0.0F), 0.075F), stroke(p, knot, end, 0.055F));

        glm::vec3 colour = paper;
        const auto lay = [&](float away, const glm::vec3& with) {
            colour = glm::mix(colour, ink, glm::smoothstep(0.024F, 0.012F, away));
            colour = glm::mix(colour, with, glm::smoothstep(0.004F, -0.008F, away));
        };
        lay(legs, wool);
        lay(body, coat);
        lay(arms, coat);
        lay(face, paper);
        lay(scarf, wool);
        const float eye = glm::distance(p, head + glm::vec2(0.12F, 0.04F));
        const float hair = std::max(face, head.y + 0.10F - p.y);
        colour = glm::mix(colour, ink, glm::smoothstep(0.040F, 0.026F, eye));
        colour = glm::mix(colour, ink, glm::smoothstep(0.02F, 0.0F, hair));

        const float edge = std::min({ legs, body, arms, face, scarf });
        return glm::vec4(colour, glm::smoothstep(0.075F, 0.060F, edge));
    });
}

inline Picture draw_ball()
{
    return Picture(160, 160, [](glm::vec2 point) {
        const glm::vec2 p = point / 80.0F - 1.0F;
        const float out = glm::length(p);
        const glm::vec3 facing(p, std::sqrt(std::max(1.0F - out * out, 0.0F)));
        const float light = glm::dot(facing, glm::normalize(glm::vec3(-0.5F, 0.7F, 0.6F)));
        const glm::vec3 colour = glm::vec3(0.98F, 0.95F, 0.90F) * (0.55F + 0.45F * light);
        return glm::vec4(colour, glm::smoothstep(1.0F, 0.975F, out));
    });
}

/** Dusk, and the two cliffs of the room. */
inline Picture draw_evening()
{
    const float left = room.left / room.wide, right = room.right / room.wide;
    const float top = room.top / room.high;
    return Picture(1280, 720, [=](glm::vec2 point) {
        const glm::vec2 at = point / glm::vec2(1280.0F, 720.0F);
        const glm::vec3 low(0.36F, 0.24F, 0.27F), high(0.08F, 0.13F, 0.21F);
        const glm::vec3 sky = glm::mix(low, high, glm::smoothstep(0.1F, 0.95F, at.y));
        const glm::vec3 rock = glm::vec3(0.17F, 0.14F, 0.18F) * (0.6F + 0.9F * at.y);
        const bool cliff = at.y < top && (at.x < left || at.x > right);
        const float grain = glm::fract(std::sin(glm::dot(point, { 12.9898F, 78.233F })) * 43758.5F);
        return glm::vec4((cliff ? rock : sky) + 0.006F * grain, 1.0F);
    });
}

/** The same picture in another light: leaned towards a colour, and more or less see through. */
inline Picture seen_as(Picture picture, const glm::vec3& light, float much, float solid)
{
    for (size_t i = 0; i < picture.pixels.size(); i += 4) {
        for (int part = 0; part < 3; ++part) {
            const float was = picture.pixels[i + part];
            picture.pixels[i + part] = glm::mix(was, 255.0F * light[part], much);
        }
        picture.pixels[i + 3] *= solid;
    }
    return picture;
}

/** The drawings of one person: a walk, and one with the arms in the air. */
struct Book {
    std::vector<Picture> pages;

    Book(const glm::vec3& coat, const glm::vec3& wool)
    {
        for (int i = 0; i < sheet.walk; ++i) {
            const float step = i;
            pages.push_back(draw_figure(step / sheet.walk, false, i / 2, coat, wool));
        }
        pages.push_back(draw_figure(0.0F, true, sheet.walk / 2, coat, wool));
    }

    [[nodiscard]] const Picture& at(float walked, bool startled) const
    {
        const size_t page = sheet.walk * glm::fract(walked);
        return startled ? pages.back() : pages[page];
    }
};

/** Where a place in the room is in the window. */
inline glm::vec3 in_window(const glm::vec2& at)
{
    return { 2.0F * at.x / page.wide - 1.0F, 2.0F * at.y / page.high - 1.0F, 0.0F };
}

/** A picture hung in the window, that can be fainter than it was made. */
struct Hung {
    std::shared_ptr<Buffers::TextureBuffer> buffer;
    const Picture* shows {};
    float solid { -1.0F };

    Hung(const Picture& picture, const glm::vec2& size, const std::shared_ptr<Core::Window>& window,
        int order)
        : buffer(vega.TextureBuffer(picture.wide, picture.high,
                     Portal::Graphics::ImageFormat::RGBA8_SRGB, picture.pixels.data())
              | Graphics)
    {
        buffer->setup_rendering({ .target_window = window, .draw_priority = order });
        buffer->get_render_processor()->enable_alpha_blending();
        spread(size);
        show(picture, 0.0F);
    }

    void spread(const glm::vec2& size)
    {
        buffer->set_scale(size.x / page.wide, size.y / page.high);
    }

    void place(const glm::vec2& at)
    {
        const auto where = in_window(at);
        buffer->set_position(where.x, where.y);
    }

    /** Puts a person's feet at a place, looking one way. */
    void stand(const glm::vec2& feet, float way)
    {
        spread({ way * sheet.wide, sheet.high });
        place(feet + glm::vec2(0.0F, 0.5F * sheet.high - sheet.feet));
    }

    /** Shows a picture. It is sent again only when it, or how solid it is, has changed. */
    void show(const Picture& picture, float how_solid)
    {
        how_solid = Kinesis::snap(glm::clamp(how_solid, 0.0F, 1.0F), 0.05F);
        if (how_solid == solid && (&picture == shows || solid == 0.0F)) {
            return;
        }
        shows = &picture;
        solid = how_solid;
        const auto seen = seen_as(picture, {}, 0.0F, solid);
        buffer->set_pixel_data(seen.pixels.data(), seen.pixels.size());
    }
};

using Path = std::shared_ptr<Nodes::GpuSync::PathGeneratorNode>;

/** A line in the window that the string can be laid along. */
inline Path draw_line(const std::shared_ptr<Core::Window>& window, int order)
{
    auto path = vega.PathGeneratorNode(Kinesis::InterpolationMode::LINEAR, 2, string.points);
    auto drawn = vega.GeometryBuffer(path | Graphics) | Graphics;
    drawn->setup_rendering({ .target_window = window, .draw_priority = order });
    return path;
}

/** Lays a part of the string along a line. A part with nothing in it is out of sight. */
inline void lay(
    const Path& path, std::span<const float> up, int from, int to, const glm::vec3& colour)
{
    std::vector<Kakshya::LineVertex> points;
    for (int i = from; i < to; ++i) {
        points.push_back(
            { .position = in_window({ room.left + i * string.apart, room.top + up[i] }),
                .color = glm::vec4(colour, 1.0F),
                .thickness = 1.0F });
    }
    if (points.size() < 2) {
        points.assign(2, { .position = glm::vec3(3.0F, 3.0F, 0.0F) });
    }
    path->set_control_points(points);
}

/** A key with an arrow on it. The arrow points along a direction. */
inline Picture draw_key(const glm::vec2& along)
{
    return Picture(96, 96, [along](glm::vec2 point) {
        const glm::vec2 p = point / 48.0F - 1.0F, side(-along.y, along.x);
        const glm::vec2 tip = 0.42F * along, tail = -0.42F * along;
        const float arrow = std::min(
            { stroke(p, tail, tip, 0.075F), stroke(p, tip, tip - 0.34F * (along - side), 0.075F),
                stroke(p, tip, tip - 0.34F * (along + side), 0.075F) });
        const glm::vec2 corner = glm::max(glm::abs(p) - 0.62F, 0.0F);
        const float cap = glm::length(corner) - 0.24F;
        const glm::vec3 colour = glm::mix(glm::vec3(0.93F, 0.90F, 0.83F),
            glm::vec3(0.17F, 0.19F, 0.30F), glm::smoothstep(0.02F, -0.02F, arrow));
        return glm::vec4(colour, glm::smoothstep(0.02F, -0.02F, cap));
    });
}
