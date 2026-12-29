#pragma once

#include "drawing.hpp"
#include "scene.hpp"
#include "turns.hpp"
#include "voice.hpp"

/** Everything that is seen, drawn sixty times a second from what the others have left in the scene.
 */
struct Stage {
    static constexpr float passed = 1.0F / 60.0F;
    static constexpr glm::vec3 warm { 1.0F, 0.62F, 0.22F }, cool { 0.30F, 0.52F, 1.0F };
    static constexpr glm::vec3 torn_red { 1.0F, 0.12F, 0.08F };

    Book figure_book { { 0.88F, 0.38F, 0.22F }, { 0.25F, 0.58F, 0.64F } };
    Book visitor_book { { 0.42F, 0.55F, 0.86F }, { 0.80F, 0.84F, 0.95F } };
    Picture evening = draw_evening(), round = draw_ball();
    Hung sky, old_ball, other, maybe, figure, ball;
    Path old_line, torn_line, new_line;
    std::shared_ptr<Nodes::GpuSync::PointCollectionNode> dots = vega.PointCollectionNode();
    Voice now_voice { 220.0F, { 0 } }, then_voice { 329.6F, { 1 } };

    Visitor visitor;
    Turns turns;
    std::atomic<int> favoured { -1 }; ///< by a key, not yet taken in
    std::atomic<bool> turning { true };
    std::shared_ptr<Buffers::TextBuffer> words;
    std::string said;

    /** How far behind now the past is. It drifts, so then runs faster and slower than now. */
    Kinesis::TimeMap ago = Kinesis::TimeMaps::triangle(2.5, 5.5, 0.3, 4.0);
    World torn; ///< the string as it was when it broke
    int pictures {}, replaced {};
    double ball_shown {}; ///< when the ball was last drawn
    float turned {}; ///< from now being solid, at 0, to then
    float fallen { 9.0F }; ///< seconds since the string broke
    size_t chosen {};

    explicit Stage(const std::shared_ptr<Core::Window>& window)
        : sky(evening, { room.wide, room.high }, window, 0)
        , old_ball(round, glm::vec2(2.0F * bouncing.size), window, 1)
        , other(visitor_book.pages[0], { sheet.wide, sheet.high }, window, 2)
        , maybe(figure_book.pages[0], { sheet.wide, sheet.high }, window, 3)
        , figure(figure_book.pages[0], { sheet.wide, sheet.high }, window, 6)
        , ball(round, glm::vec2(2.0F * bouncing.size), window, 7)
        , old_line(draw_line(window, 4))
        , torn_line(draw_line(window, 5))
        , new_line(draw_line(window, 8))
    {
        sky.place({ 0.5F * room.wide, 0.5F * room.high });
        sky.show(evening, 1.0F);
        auto dotted = vega.GeometryBuffer(dots | Graphics) | Graphics;
        dotted->setup_rendering({ .target_window = window, .draw_priority = 5 });

        const glm::uvec2 line(1200, 96);
        words = Portal::Text::press(" ", { .render_bounds = line }) | Graphics;
        words->set_scale(1200.0F / 1280.0F, 96.0F / 720.0F);
        words->set_position(0.0F, -0.98F);
        words->setup_rendering({ .target_window = window, .draw_priority = 9 });
    }

    void picture(Scene& scene)
    {
        const World now = scene.now.get();
        take_turns(scene);
        const int between = remember(scene, now);
        if (now.whole()) {
            now_voice.hear(now, 1.0 - 0.75 * turned);
        } else {
            torn = now;
        }
        then_voice.hear(scene.then, 0.3 + 0.7 * turned);

        const float is = glm::mix(1.0F, 0.28F, turned), was = glm::mix(0.34F, 1.0F, turned);
        draw_strings(now, is, scene.then, was);
        draw_people(now, is, scene.then, was);
        draw_what_may_come(scene, now, is);
        tell(scene, between);
    }

private:
    /** Lets the three times take turns, and tells the others how worn each of them is. */
    void take_turns(Scene& scene)
    {
        if (const int which = favoured.exchange(-1); which >= 0) {
            for (int i = 0; i < 3; ++i) {
                turns.strong[i] = i == which ? 1.0 : 0.4 * turns.strong[i];
            }
        }
        if (replaced != scene.replaced) {
            replaced = scene.replaced;
            fallen = 0.0F;
            turns.replaced();
        } else if (turning) {
            turns.pass(passed);
        }
        scene.foresight = turns.keen(Turns::NOT_YET);
        scene.coarse = turns.coarse();
        const bool then_is_stronger = turns.strong[Turns::THEN] > turns.strong[Turns::NOW];
        turned = Kinesis::damp(turned, then_is_stronger ? 1.0F : 0.0F, 0.2F, passed);
    }

    /** Keeps this moment, or not when memory is worn, and finds the one to show as the past. */
    int remember(Scene& scene, const World& now)
    {
        const int between = 1.0F + 17.0F * (1.0F - turns.keen(Turns::THEN));
        if (++pictures % between == 0 && now.whole()) {
            scene.kept->append(std::make_shared<const World>(now), now.time);
        }
        const auto kept = scene.kept->sample(now.time - ago(now.time));
        scene.then = kept ? *kept : now;
        return between;
    }

    /** Lines and points are never see through, so a faint one is nearer to the dusk behind it. */
    static glm::vec3 faint(const glm::vec3& colour, float solid)
    {
        return glm::mix(glm::vec3(0.10F, 0.06F, 0.08F), colour, solid * solid);
    }

    void draw_strings(const World& now, float is, const World& then, float was)
    {
        const auto small = [](World broken) { // it is all over the place
            for (float& up : broken.up) {
                up *= 0.12F;
            }
            return broken.up;
        };
        const bool whole = now.whole();
        lay(new_line, whole ? now.up : small(now), 0, string.points,
            faint(whole ? warm : torn_red, is));
        lay(old_line, then.up, 0, string.points, faint(cool, was));

        fallen += passed;
        auto threads = small(torn);
        for (int i = 0; i < string.points; ++i) {
            threads[i] -= fallen * fallen * (3.0F + 2.0F * std::sin(i * 1.7F));
        }
        const float left = std::max(1.0F - 0.5F * fallen, 0.0F);
        lay(torn_line, threads, 0, left > 0.0F ? string.points : 0, faint(torn_red, left));
    }

    void draw_people(const World& now, float is, const World& then, float was)
    {
        const auto& one = now.figure;
        if (now.whole()) {
            if (std::abs(now.time - ball_shown) >= now.ball_stays) { // at a pace of its own
                ball_shown = now.time;
                ball.place(now.ball);
            }
            figure.stand(one.at, one.way);
            figure.show(figure_book.at(one.walked, one.fright > 0.0F), is);
        }
        ball.show(round, is);
        old_ball.place(then.ball);
        old_ball.show(round, was);
        other.stand(visitor.at, visitor.way);
        other.show(visitor_book.at(visitor.walked, visitor.fright > 0.0F), was);
    }

    void draw_what_may_come(Scene& scene, const World& now, float is)
    {
        const glm::vec3 white(1.0F, 0.95F, 0.86F), good(0.25F, 0.95F, 0.5F), bad(1.0F, 0.15F, 0.1F);
        std::vector<Kakshya::PointVertex> places;
        const auto dot = [&places](const glm::vec2& at, const glm::vec3& colour, float size) {
            places.push_back(
                { .position = in_window(at), .color = glm::vec4(colour, 1.0F), .size = size });
        };

        float shows = 0.0F;
        if (const auto sight = scene.sight.read()) {
            for (size_t i = 0; i < sight->futures.size(); ++i) {
                const auto& future = sight->futures[i];
                const bool likely = i == sight->chosen;
                const float solid
                    = (likely ? 1.0F : 0.55F) * glm::mix(0.4F, 1.0F, scene.foresight.load());
                for (const auto& place : future.places) {
                    if (place.time > now.time) {
                        dot(place.ball, faint(white, solid), likely ? 12.0F : 6.0F);
                        dot(place.figure + glm::vec2(0.0F, 0.9F),
                            faint(future.hit ? bad : good, solid), likely ? 14.0F : 7.0F);
                    }
                }
            }
            shows = draw_choice(scene, *sight, now) ? 0.30F * is : 0.0F;
        }
        maybe.show(figure_book.pages[6], shows);
        dots->set_points(places);
    }

    /** Stands a faint figure where the one it has chosen leads, if that is somewhere else. */
    bool draw_choice(Scene& scene, const Foresight& sight, const World& now)
    {
        const auto& places = sight.futures[sight.chosen].places;
        if (sight.chosen != chosen) {
            chosen = sight.chosen;
            constexpr std::array notes { 0.0F, 660.0F, 740.0F, 880.0F, 990.0F };
            if (chosen > 0) {
                note(notes[chosen], 0.035, 0.09);
            }
        }
        if (places.empty()) {
            return false;
        }
        const auto& end = places[std::min<size_t>(places.size() - 1, 9)];
        maybe.stand(end.figure, end.figure.x < now.figure.at.x ? -1.0F : 1.0F);
        return sight.chosen > 0 && end.time > now.time;
    }

    void tell(const Scene& scene, int between)
    {
        if (pictures % 12 != 0) {
            return;
        }
        const auto sight = scene.sight.read();
        const auto now = std::format("then: {} a second      now: {} steps      not yet: {} tried",
            60 / between, life.steps / life.coarser[scene.coarse],
            sight ? sight->futures.size() : 0);
        if (now != said) {
            said = now;
            Portal::Text::repress(words, said);
        }
    }
};
