#pragma once

#include "drawing.hpp"
#include "scene.hpp"
#include "turns.hpp"

namespace Forma = Portal::Forma;

/** How a strand is laid out: so many moments each way from now, in the part beside the room. */
constexpr struct {
    int moments = 90;
    double apart = 0.1; ///< seconds from one to the next
    float left = 2.0F * (page.wide - page.panel) / page.wide - 1.0F;
} chart;

/**
 * @brief Three strands beside the room, one for each time.
 *
 * On a strand, left is how strong that time has been, the handle is how strong it is, and right is
 * where it is going. Take a handle and put it somewhere: what is to come is worked out again as you
 * move, for all three. Let go, and it takes its turns with the others from there.
 */
struct Panel {
    using Lines = std::vector<float>; ///< seven to a line: two ends and a colour
    using Text = std::shared_ptr<Forma::MappedState<float>>;

    struct Strand {
        Kinesis::AABB2D box;
        glm::vec3 colour;
        std::vector<double> been;
        std::string said;
        Text words;
    };

    Forma::Surface surface;
    std::array<Strand, 3> strands;
    Forma::Mapped<Lines> ground, lines, handles;
    std::shared_ptr<Forma::MappedState<bool>> by_itself;
    std::array<std::shared_ptr<Buffers::TextBuffer>, 3> notes; ///< what each time is, in words
    std::string turning = "they take turns", pointing = "point at one to ask";
    double since {};
    double now {}; ///< the time of the present, when it was last drawn

    explicit Panel(const std::shared_ptr<Core::Window>& window, const std::shared_ptr<Turns>& turns,
        Gaps& gaps)
        : surface(Forma::create_surface({ .window = window, .name = "times" }))
    {
        const glm::vec2 pixel(
            2.0F / window->get_create_info().width, 2.0F / window->get_create_info().height);
        const auto still = [](auto& surface, auto& mapped) {
            surface.layer().set_interactive(mapped.element.id, false);
        };
        ground = Forma::create_element<Lines>(surface, Forma::Geometry::tinted_boxes(pixel, 0.0F),
            {}, Portal::Graphics::PrimitiveTopology::TRIANGLE_LIST);
        lines = Forma::create_element<Lines>(surface, Forma::Geometry::tinted_lines(2.0F), {},
            Portal::Graphics::PrimitiveTopology::LINE_LIST);
        handles = Forma::create_element<Lines>(surface, Forma::Geometry::tinted_boxes(pixel, 7.0F),
            {}, Portal::Graphics::PrimitiveTopology::TRIANGLE_LIST);
        still(surface, ground);
        still(surface, lines);
        still(surface, handles);

        const std::array colours { glm::vec3(0.30F, 0.52F, 1.0F), glm::vec3(1.0F, 0.55F, 0.18F),
            glm::vec3(0.25F, 0.95F, 0.5F) };
        for (int i = 0; i < 3; ++i) {
            Strand& strand = strands[i];
            const float top = 0.86F - 0.56F * i;
            strand.box = { .min = { chart.left + 0.03F, top - 0.40F }, .max = { 0.97F, top } };
            strand.colour = colours[i];
            strand.words
                = write({ .min = { chart.left + 0.03F, top }, .max = { 0.97F, top + 0.09F } },
                    &strand.said);

            const auto id = surface.layer()
                                .add(Forma::Element {}.with_rect(strand.box.min, strand.box.max))
                                .id();
            const auto put
                = [turns, box = strand.box, which = Turns::Time(i)](uint32_t, glm::vec2 at) {
                      turns->held = which;
                      turns->strong[which]
                          = Kinesis::map_clamped(at.y, box.min.y, box.max.y, 0.04F, 1.0F);
                  };
            const auto take = [this, i, put](uint32_t place, glm::vec2 at) {
                notes[i]->set_position(5.0F, 0.0F); // the hand knows, so out of the way
                put(place, at);
            };
            surface.ctx().subscribe_drag(id, IO::MouseButtons::Left, take, put,
                [turns](uint32_t, glm::vec2) { turns->held.reset(); });
            explain(window, i, id);
            if (i == Turns::THEN) {
                rub_out(id, gaps);
            }
        }

        const Kinesis::AABB2D box { .min = { chart.left + 0.03F, -0.94F },
            .max = { chart.left + 0.07F, -0.87F } };
        by_itself = Forma::create<bool>(
            surface, Forma::Geometry::toggle(box, glm::vec3(0.10F), glm::vec3(0.75F)), true)
                        .state;
        write({ .min = { chart.left + 0.09F, -0.95F }, .max = { 0.97F, -0.86F } }, &turning)
            ->write(1.0F);
        write({ .min = { chart.left + 0.03F, -0.80F }, .max = { 0.97F, -0.71F } }, &pointing)
            ->write(1.0F);
    }

    /** The other button on the blue strand takes moments out of the past. */
    void rub_out(uint32_t strand, Gaps& gaps)
    {
        const auto& box = strands[Turns::THEN].box;
        const auto rub = [this, &gaps, middle = box.center().x,
                             half = 0.5F * (box.max.x - box.min.x)](uint32_t, glm::vec2 at) {
            const double from_now = chart.moments * chart.apart * (at.x - middle) / half;
            for (int i = -2; i <= 2 && from_now < 0.0; ++i) {
                gaps.rub_out(now + from_now + 0.1 * i);
            }
        };
        surface.ctx().subscribe_drag(
            strand, IO::MouseButtons::Right, rub, rub, [](uint32_t, glm::vec2) { });
    }

    /** Says what a time is, beside its strand, for as long as the pointer is on it. */
    void explain(const std::shared_ptr<Core::Window>& window, int which, uint32_t strand)
    {
        const std::array words {
            "  THEN is what has been.\n"
            "  The blue person walks on the string as it was,\n"
            "  as long ago as the pale line shows.\n"
            "  High: all of it is kept. Low: it jumps.\n"
            "  Drag the blue string onto the yellow one:\n"
            "  that moment is now again.",
            "  NOW is what is happening.\n"
            "  The orange person, on the yellow string.\n"
            "  High: it is worked out finely, and holds.\n"
            "  Low: too coarsely, and it breaks.\n"
            "  Drag one person onto the other:\n"
            "  they trade times.",
            "  NOT YET is what may come.\n"
            "  The dotted trails: what could happen next.\n"
            "  High: five ways, two seconds ahead.\n"
            "  Low: one way, and hardly ahead at all.\n"
            "  Press on a trail, and you are there.",
        };
        const glm::uvec2 size(520, 190);
        const glm::vec2 whole(window->get_create_info().width, window->get_create_info().height);
        const glm::vec2 part = glm::vec2(size) / whole;
        auto& note = notes[which];
        note = Portal::Text::press(words[which],
                   { .color
                       = glm::vec4(glm::mix(glm::vec3(1.0F), strands[which].colour, 0.25F), 1.0F),
                       .background = { 0.02F, 0.02F, 0.03F, 0.94F },
                       .render_bounds = size })
            | Graphics;
        note->set_scale(part.x, part.y);
        note->set_position(5.0F, 0.0F); // out of sight
        note->setup_rendering({ .target_window = window, .draw_priority = 20 });

        const auto& box = strands[which].box;
        const auto title = surface.layer()
                               .add(Forma::Element {}.with_rect(
                                   { box.min.x, box.max.y }, { box.max.x, box.max.y + 0.10F }))
                               .id();
        const glm::vec2 beside(chart.left - part.x - 0.02F, box.center().y);
        for (const uint32_t place : { strand, title }) {
            surface.ctx().on_enter(
                place, [note, beside](uint32_t) { note->set_position(beside.x, beside.y); });
            surface.ctx().on_leave(place, [note](uint32_t) { note->set_position(5.0F, 0.0F); });
        }
    }

    /** Words that are drawn again when what they say has changed. */
    Text write(const Kinesis::AABB2D& box, const std::string* said)
    {
        auto words = std::make_shared<Forma::MappedState<float>>();
        Forma::readout(surface, box, words, [said](float) { return *said; });
        return words;
    }

    void say(int which, std::string what)
    {
        Strand& strand = strands[which];
        if (strand.said != what) {
            strand.said = std::move(what);
            strand.words->write(strand.words->value + 1.0F);
        }
    }

    /** @param ago how far back the past is that is being shown */
    void draw(const Turns& turns, double passed, double time, double ago, const Gaps& gaps)
    {
        now = time;
        since += passed;
        const bool next = since >= chart.apart;
        since -= next ? chart.apart : 0.0;

        std::array<std::vector<double>, 3> to_come;
        for (Turns ahead = turns; to_come[0].size() < chart.moments;) {
            ahead.held.reset(); // as if you let go now
            for (int i = 0; i < 3; ++i) {
                to_come[i].push_back(ahead.strong[i]);
            }
            for (int step = 0; step < 6 && by_itself->value; ++step) {
                ahead.pass(chart.apart / 6.0);
            }
        }

        const glm::vec3 dark(0.012F, 0.012F, 0.018F), well(0.028F, 0.028F, 0.04F);
        Lines grounds { chart.left, 1.0F, -1.0F, 1.0F, dark.r, dark.g, dark.b }, drawn, held;
        for (int i = 0; i < 3; ++i) {
            Strand& strand = strands[i];
            const auto& box = strand.box;
            grounds.insert(grounds.end(),
                { box.min.x, box.max.x, box.min.y, box.max.y, well.r, well.g, well.b });
            if (next || strand.been.empty()) {
                strand.been.push_back(turns.strong[i]);
                if (strand.been.size() > chart.moments) {
                    strand.been.erase(strand.been.begin());
                }
            }

            const float middle = box.center().x, half = 0.5F * (box.max.x - box.min.x);
            const auto at = [&](float from_now, float strong) {
                return glm::vec2(middle + half * from_now / chart.moments,
                    Kinesis::map_clamped(strong, 0.0F, 1.05F, box.min.y, box.max.y));
            };
            const auto line = [&drawn](const glm::vec2& a, const glm::vec2& b, const glm::vec3& c) {
                drawn.insert(drawn.end(), { a.x, a.y, b.x, b.y, c.r, c.g, c.b });
            };
            const int kept = strand.been.size();
            const bool past = i == Turns::THEN;
            if (past) {
                const float shown = at(-ago / chart.apart, 0.0F).x;
                line({ shown, box.min.y }, { shown, box.max.y }, glm::vec3(0.45F));
            }
            for (int k = 1; k < kept; ++k) {
                if (past && gaps.has(now + (k - kept) * chart.apart)) {
                    continue;
                }
                line(at(k - 1 - kept, strand.been[k - 1]), at(k - kept, strand.been[k]),
                    0.75F * strand.colour);
            }
            for (int k = 1; k < chart.moments; k += 2) { // broken, since it has not happened
                const bool breaks = i == Turns::NOW && to_come[i][k] < balance.worn.back();
                line(at(k - 1, to_come[i][k - 1]), at(k, to_come[i][k]),
                    breaks ? glm::vec3(1.0F, 0.06F, 0.04F) : 0.45F * strand.colour);
            }
            line({ middle, box.min.y }, { middle, box.max.y }, glm::vec3(0.10F));

            const glm::vec2 hand = at(0.0, turns.strong[i]);
            const bool taken = turns.held && *turns.held == i;
            const float wide = taken ? 0.017F : 0.012F;
            const glm::vec3 c = taken ? glm::vec3(1.0F) : strand.colour;
            held.insert(held.end(),
                { hand.x - wide, hand.x + wide, hand.y - 2.2F * wide, hand.y + 2.2F * wide, c.r,
                    c.g, c.b });
        }
        for (const auto& [mapped, value] :
            { std::pair { &ground, &grounds }, { &lines, &drawn }, { &handles, &held } }) {
            mapped->state->write(*value);
            mapped->sync(&surface.layer());
        }
    }
};
