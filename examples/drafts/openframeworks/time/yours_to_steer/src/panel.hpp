#pragma once

#include "drawing.hpp"
#include "turns.hpp"

namespace Forma = Portal::Forma;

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

    static constexpr int moments = 90; ///< each way from now
    static constexpr double apart = 0.1; ///< seconds from one to the next
    static constexpr float left = 2.0F * (page.wide - page.panel) / page.wide - 1.0F;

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
    double since {};

    explicit Panel(const std::shared_ptr<Core::Window>& window, const std::shared_ptr<Turns>& turns)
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
            strand.box = { .min = { left + 0.03F, top - 0.40F }, .max = { 0.97F, top } };
            strand.colour = colours[i];
            strand.words = write(
                { .min = { left + 0.03F, top }, .max = { 0.97F, top + 0.09F } }, &strand.said);

            const auto id = surface.layer()
                                .add(Forma::Element {}.with_rect(strand.box.min, strand.box.max))
                                .id();
            const auto put
                = [turns, box = strand.box, which = Turns::Time(i)](uint32_t, glm::vec2 at) {
                      turns->held = which;
                      turns->strong[which]
                          = Kinesis::map_clamped(at.y, box.min.y, box.max.y, 0.04F, 1.0F);
                  };
            surface.ctx().subscribe_drag(id, IO::MouseButtons::Left, put, put,
                [turns](uint32_t, glm::vec2) { turns->held.reset(); });
        }

        const Kinesis::AABB2D box { .min = { left + 0.03F, -0.94F },
            .max = { left + 0.07F, -0.87F } };
        by_itself = Forma::create<bool>(
            surface, Forma::Geometry::toggle(box, glm::vec3(0.10F), glm::vec3(0.75F)), true)
                        .state;
        static std::string turning = "they take turns";
        write({ .min = { left + 0.09F, -0.95F }, .max = { 0.97F, -0.86F } }, &turning)->write(1.0F);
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

    void draw(const Turns& turns, double passed)
    {
        since += passed;
        const bool next = since >= apart;
        since -= next ? apart : 0.0;

        std::array<std::vector<double>, 3> to_come;
        for (Turns ahead = turns; to_come[0].size() < moments;) {
            ahead.held.reset(); // as if you let go now
            for (int i = 0; i < 3; ++i) {
                to_come[i].push_back(ahead.strong[i]);
            }
            for (int step = 0; step < 6 && by_itself->value; ++step) {
                ahead.pass(apart / 6.0);
            }
        }

        const glm::vec3 dark(0.012F, 0.012F, 0.018F), well(0.028F, 0.028F, 0.04F);
        Lines grounds { left, 1.0F, -1.0F, 1.0F, dark.r, dark.g, dark.b }, drawn, held;
        for (int i = 0; i < 3; ++i) {
            Strand& strand = strands[i];
            const auto& box = strand.box;
            grounds.insert(grounds.end(),
                { box.min.x, box.max.x, box.min.y, box.max.y, well.r, well.g, well.b });
            if (next || strand.been.empty()) {
                strand.been.push_back(turns.strong[i]);
                if (strand.been.size() > moments) {
                    strand.been.erase(strand.been.begin());
                }
            }

            const float middle = box.center().x, half = 0.5F * (box.max.x - box.min.x);
            const auto at = [&](float from_now, float strong) {
                return glm::vec2(middle + half * from_now / moments,
                    Kinesis::map_clamped(strong, 0.0F, 1.05F, box.min.y, box.max.y));
            };
            const auto line = [&drawn](const glm::vec2& a, const glm::vec2& b, const glm::vec3& c) {
                drawn.insert(drawn.end(), { a.x, a.y, b.x, b.y, c.r, c.g, c.b });
            };
            const int kept = strand.been.size();
            for (int k = 1; k < kept; ++k) {
                line(at(k - 1 - kept, strand.been[k - 1]), at(k - kept, strand.been[k]),
                    0.75F * strand.colour);
            }
            for (int k = 1; k < moments; k += 2) { // broken, since it has not happened
                const bool breaks = i == Turns::NOW && to_come[i][k] < Turns::worn.back();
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
