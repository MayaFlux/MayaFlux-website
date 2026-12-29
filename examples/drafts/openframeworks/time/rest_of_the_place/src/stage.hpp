#pragma once

#include "drawing.hpp"
#include "panel.hpp"
#include "scene.hpp"
#include "voice.hpp"

#include "MayaFlux/Buffers/State/RelaxationStepProcessor.hpp"

/** The colours of the strings. */
constexpr struct {
    glm::vec3 warm { 1.0F, 0.62F, 0.22F };
    glm::vec3 cool { 0.30F, 0.52F, 1.0F };
    glm::vec3 torn { 1.0F, 0.12F, 0.08F };
} tint;

/** Lines and points are never see through, so a faint one is nearer to the dusk behind it. */
inline glm::vec3 faint(const glm::vec3& colour, float solid)
{
    return glm::mix(glm::vec3(0.10F, 0.06F, 0.08F), colour, solid * solid);
}

/** Everything that is seen, drawn sixty times a second from what the others have left in the scene.
 */
struct Stage {
    Book figure_book { { 0.88F, 0.38F, 0.22F }, { 0.25F, 0.58F, 0.64F } };
    Book visitor_book { { 0.42F, 0.55F, 0.86F }, { 0.80F, 0.84F, 0.95F } };
    Picture evening = draw_evening(), round = draw_ball();
    Hung sky, old_ball, other, maybe, figure, ball, carried;
    Picture bare { easel.wide, easel.high, [](glm::vec2) { return glm::vec4(0.0F); } };
    Picture empty { patch.wide * patch.across, patch.high * patch.across,
        [](glm::vec2) { return glm::vec4(0.0F); } };
    std::vector<Hung> cliffs; ///< the two paintings
    Hung cells;
    int landed {}; ///< landings of the ball, as last seen
    std::shared_ptr<Buffers::RelaxationGridBuffer> smoke;
    std::atomic<float> puff { 0.0F }; ///< what comes off a string that has just given way
    std::atomic<glm::vec4> stirs_ball { glm::vec4(0.0F) }, stirs_figure { glm::vec4(0.0F) };
    glm::vec2 last_figure {};
    Hung left_behind, ball_left_behind; ///< of the present that was, for a moment
    Path old_line, torn_line, other_torn, new_line, carried_line;
    std::shared_ptr<Nodes::GpuSync::PointCollectionNode> dots = vega.PointCollectionNode();
    Voice now_voice { 220.0F, { 0 } }, then_voice { 329.6F, { 1 } };

    Visitor visitor;
    std::shared_ptr<Turns> turns = make_persistent_shared<Turns>();
    Panel panel;

    /** How far behind now the past is. It drifts, so then runs faster and slower than now. */
    Kinesis::TimeMap ago = Kinesis::TimeMaps::triangle(2.5, 5.5, 0.3, 4.0);
    World torn; ///< the string as it was when it broke
    int pictures {}, replaced {}, swapped {};
    bool crossed {}; ///< the two people live in each other's time
    double ball_shown {}; ///< when the ball was last drawn
    float turned {}; ///< from now being solid, at 0, to then
    float fallen { 9.0F }; ///< seconds since the string broke
    size_t chosen {};

    Stage(const std::shared_ptr<Core::Window>& window, Gaps& gaps)
        : sky(evening, { room.wide, room.high }, window, 0)
        , old_ball(round, glm::vec2(2.0F * bouncing.size), window, 1)
        , other(visitor_book.pages[0], { sheet.wide, sheet.high }, window, 2)
        , maybe(figure_book.pages[0], { sheet.wide, sheet.high }, window, 3)
        , figure(figure_book.pages[0], { sheet.wide, sheet.high }, window, 6)
        , ball(round, glm::vec2(2.0F * bouncing.size), window, 7)
        , carried(figure_book.pages[0], { sheet.wide, sheet.high }, window, 9)
        , cells(empty, { room.right - room.left, patch.high * patch.cell }, window, 2)
        , left_behind(figure_book.pages[0], { sheet.wide, sheet.high }, window, 4)
        , ball_left_behind(round, glm::vec2(2.0F * bouncing.size), window, 4)
        , old_line(draw_line(window, 4))
        , torn_line(draw_line(window, 5))
        , other_torn(draw_line(window, 5))
        , new_line(draw_line(window, 8))
        , carried_line(draw_line(window, 9))
        , panel(window, turns, gaps)
    {
        sky.place({ 0.5F * room.wide, 0.5F * room.high });
        sky.show(evening, 1.0F);
        cells.place({ 0.5F * (room.left + room.right), 0.5F * patch.high * patch.cell });
        const glm::vec2 size(cliff.wide, 2.0F);
        for (const float from : { 0.0F, room.right }) {
            cliffs.emplace_back(bare, size, window, 2);
            cliffs.back().place(glm::vec2(from, room.top) + 0.5F * size);
        }
        let_smoke_in(window);
        auto dotted = vega.GeometryBuffer(dots | Graphics) | Graphics;
        dotted->setup_rendering({ .target_window = window, .draw_priority = 5 });
    }

    void picture(Scene& scene)
    {
        const World now = scene.now.get();
        scene.steering.pass(life.picture);
        cross(scene, now);
        take_turns(scene);
        const int between = remember(scene, now);
        if (now.whole()) {
            now_voice.hear(now, 1.0 - 0.75 * turned);
        }
        then_voice.hear(scene.then, scene.past ? 0.3 + 0.7 * turned : 0.0);
        for (auto& reach : scene.reach) {
            reach = std::min(reach + 0.12F * life.picture, 2.0F);
        }

        const float is = glm::mix(1.0F, 0.28F, turned), was = glm::mix(0.34F, 1.0F, turned);
        draw_strings(now, is, scene.then, scene.past ? was : 0.0F);
        draw_people(now, is, scene.then, was, scene.past);
        draw_place(scene, now);
        draw_what_may_come(scene, now, is);
        draw_carried(scene, now);
        tell(scene, between);
    }

private:
    /** Whoever lived in the past goes on in the present, from where they were, and the other way.
     */
    void cross(Scene& scene, const World& now)
    {
        if (scene.trade.exchange(false)) {
            World next = now;
            next.figure.at = visitor.at;
            next.figure.way = visitor.way;
            next.figure.rise = 0.0F;
            visitor.at = now.figure.at;
            visitor.way = now.figure.way;
            visitor.rise = 0.0F;
            crossed = !crossed;
            put(scene, next);
            note(440.0F, 0.04, 0.12);
        }
        scene.visitor_at = visitor.at;
        if (swapped != scene.swapped) {
            swapped = scene.swapped;
            fallen = 0.0F;
            torn = scene.broke.get();
            note(660.0F, 0.04, 0.12);
        }
    }

    [[nodiscard]] const Book& book_of(bool of_visitor) const
    {
        return of_visitor == crossed ? figure_book : visitor_book;
    }

    /** Air on the graphics card, that everything in the room stirs. It cannot be put back. */
    void let_smoke_in(const std::shared_ptr<Core::Window>& window)
    {
        using Grid = Buffers::RelaxationGridBuffer;
        constexpr auto four = Kakshya::GpuDataFormat::VEC4_F32;
        smoke = vega.evolve(
            Grid::GridConfig {
                .width = 320,
                .height = 180,
                .rule = { .state = four,
                    .shader = "smoke_rule.comp.spv",
                    .constants = std::vector<Grid::GridConfig::Constant>(10, 0.0F) },
                .emit = { .state = four, .shader = "smoke_emit.comp.spv" },
            },
            { .target_window = window,
                .vertex_shader = "smoke.vert.spv",
                .fragment_shader = "smoke.frag.spv",
                .draw_priority = 1 });
        smoke->get_render_processor()->enable_alpha_blending();
        auto step = smoke->step_processor();
        step->feed(
            "clock",
            [this] { return Kakshya::GpuValue { glm::vec2(pictures / 60.0F, puff.load()) }; }, 8);
        step->feed("ball", [this] { return Kakshya::GpuValue { stirs_ball.load() }; }, 16);
        step->feed("figure", [this] { return Kakshya::GpuValue { stirs_figure.load() }; }, 32);
    }

    /** The stones as far as they are painted, the cells as they last grew, and what stirs the air.
     */
    void draw_place(Scene& scene, const World& now)
    {
        const float to_cells = 320.0F / room.wide;
        const glm::vec2 body = now.figure.at + glm::vec2(0.0F, 0.9F);
        const glm::vec2 walks = glm::clamp((body - last_figure) / life.picture, -6.0F, 6.0F);
        last_figure = body;
        stirs_ball = glm::vec4(to_cells * now.ball, 1.2F * now.ball_goes);
        stirs_figure = glm::vec4(to_cells * body, 2.0F * walks);
        puff = std::max(puff - 2.0F * life.picture, 0.0F);

        const bool lands = std::exchange(landed, now.landings) != now.landings;
        for (int i = 0; i < 2; ++i) {
            const glm::vec2 corner(i == 0 ? 0.0F : room.right, room.top);
            Stones stones = scene.stones[i].get();
            stones.push(now.figure.at - corner, { 0.0F, -9.0F * life.picture });
            if (lands) {
                stones.push(now.ball - corner, { 0.25F * now.ball_goes.x, -2.2F });
            }
            stones.pass(life.picture);
            scene.stones[i].set(stones);
            const auto canvas = scene.painters[i].shows.read();
            if (canvas && pictures % 2 == i) { // in turns, since each is sent whole
                cliffs[i].buffer->set_pixel_data(canvas->pixels.data(), canvas->pixels.size());
            }
        }
        if (torn.torn() && fallen < 1.5F) { // what falls into the cells clears them
            for (int i = 0; i < string.points; i += 6) {
                const glm::vec2 at(room.left + i * string.apart, room.top + torn.up[i]);
                if (at.y > 0.0F && at.y < patch.high * patch.cell) {
                    if (!scene.cells.cuts.push(glm::vec2(at))) {
                        break;
                    }
                }
            }
        }
        draw_cells(scene);
    }

    void draw_cells(const Scene& scene)
    {
        const auto alive = scene.cells.alive.read();
        if (!alive || pictures % 4 != 0) {
            return;
        }
        constexpr int side = patch.across - 1;
        Picture picture = empty;
        for (int i = 0; i < patch.wide * patch.high * side * side; ++i) {
            const int which = i / (side * side), dot = i % (side * side);
            const int age = (*alive)[which];
            if (age == 0) {
                continue;
            }
            const int x = (which % patch.wide) * patch.across + dot % side;
            const int y = picture.high - 1 - (which / patch.wide) * patch.across - dot / side;
            const glm::vec3 young(150.0F, 168.0F, 96.0F), old(48.0F, 78.0F, 70.0F);
            const glm::vec3 c = glm::mix(young, old, std::min(std::sqrt(age / 24.0F), 1.0F));
            uint8_t* to = &picture.pixels[4 * (y * picture.wide + x)];
            for (int part = 0; part < 3; ++part) {
                to[part] = c[part];
            }
            to[3] = 255;
        }
        cells.buffer->set_pixel_data(picture.pixels.data(), picture.pixels.size());
    }

    /** What the hand is taking from one time to another. */
    void draw_carried(const Scene& scene, const World& now)
    {
        const glm::vec2 hand = scene.hand;
        const auto holds = scene.holds.load();
        const bool somebody = holds == Scene::FIGURE || holds == Scene::VISITOR;
        carried.stand(hand - glm::vec2(0.0F, 0.9F), now.figure.way);
        carried.show(book_of(holds == Scene::VISITOR).pages.back(), somebody ? 0.8F : 0.0F);

        auto lifted = scene.then.up;
        const float by = hand.y - scene.then.height(hand.x);
        for (float& up : lifted) {
            up += by;
        }
        lay(carried_line, lifted, 0, holds == Scene::STRING ? string.points : 0, tint.cool);
    }

    /** Lets the three times take turns, and tells the others how worn each of them is. */
    void take_turns(Scene& scene)
    {
        Turns& turns = *this->turns;
        if (replaced != scene.replaced) {
            replaced = scene.replaced;
            fallen = 0.0F;
            puff = 1.0F;
            torn = scene.broke.get(); // it was gone before a picture could be made of it
            turns.replaced();
        } else if (panel.by_itself->value) {
            turns.pass(life.picture);
        }
        scene.foresight = turns.keen(Turns::NOT_YET);
        scene.coarse = turns.coarse();
        const bool then_is_stronger = turns.strong[Turns::THEN] > turns.strong[Turns::NOW];
        turned = Kinesis::damp(turned, then_is_stronger ? 1.0F : 0.0F, 0.2F, life.picture);
    }

    /** Keeps this moment, or not when memory is worn, and finds the one to show as the past. */
    int remember(Scene& scene, const World& now)
    {
        const int between = 1.0F + 17.0F * (1.0F - turns->keen(Turns::THEN));
        if (++pictures % between == 0 && now.whole()) {
            scene.kept->append(std::make_shared<const World>(now), now.time);
        }
        const double shown = now.time - ago(now.time);
        const auto kept = scene.kept->sample(shown);
        scene.shown = shown;
        scene.past = !scene.gaps.has(shown);
        scene.then = kept ? *kept : now;
        return between;
    }

    /** The string as it is, thin and pale where it is worn. */
    void draw_now(const World& now, const glm::vec3& colour)
    {
        std::vector<Kakshya::LineVertex> points;
        for (int i = 0; i < string.points; ++i) {
            const glm::vec2 at(room.left + i * string.apart, room.top + now.up[i]);
            points.push_back({ .position = in_window(at),
                .color = glm::vec4(glm::mix(colour, tint.torn, now.worn[i]), 1.0F),
                .thickness = 1.0F - 0.75F * now.worn[i] });
        }
        new_line->set_control_points(points);
    }

    void draw_strings(const World& now, float is, const World& then, float was)
    {
        if (now.whole()) {
            draw_now(now, faint(tint.warm, is));
        }
        lay(old_line, then.up, 0, was > 0.0F ? string.points : 0, faint(tint.cool, was));

        fallen += life.picture;
        const float left = std::max(1.0F - 0.5F * fallen, 0.0F);
        const int end = left > 0.0F ? string.points : 0;
        const glm::vec3 red = faint(tint.torn, left);
        const auto& gone = torn.figure;
        const float still_there = torn.whole() ? 0.7F * left : 0.0F;
        left_behind.stand(gone.at, gone.way);
        left_behind.show(book_of(false).at(gone.walked, gone.fright > 0.0F), still_there);
        ball_left_behind.place(torn.ball);
        ball_left_behind.show(round, still_there);
        if (torn.whole()) { // it did not break. It was the present until something else was
            for (int i = 0; i < 20 && end > 0; ++i) {
                torn.step(life.picture / 20.0F, {});
            }
            lay(torn_line, torn.up, 0, end, faint(tint.warm, 0.8F * left));
            lay(other_torn, torn.up, 0, 0, red);
            return;
        }
        if (torn.torn()) { // its time goes on, though it is nobody's present any more
            for (int i = 0; i < 20 && end > 0; ++i) {
                torn.step(life.picture / 20.0F, {});
            }
            lay(torn_line, torn.up, 0, std::min(torn.cut + 1, end), red);
            lay(other_torn, torn.up, end > 0 ? torn.cut + 1 : 0, end, red);
            return;
        }
        auto threads = torn.up; // it was stepped too coarsely, and is all over the place
        for (int i = 0; i < string.points; ++i) {
            threads[i] = 0.12F * threads[i] - fallen * fallen * (3.0F + 2.0F * std::sin(i * 1.7F));
        }
        lay(torn_line, threads, 0, end, red);
        lay(other_torn, threads, 0, 0, red);
    }

    void draw_people(const World& now, float is, const World& then, float was, bool past)
    {
        const auto& one = now.figure;
        if (now.whole()) {
            if (std::abs(now.time - ball_shown) >= now.ball_stays) { // at a pace of its own
                ball_shown = now.time;
                ball.place(now.ball);
            }
            figure.stand(one.at, one.way);
            figure.show(book_of(false).at(one.walked, one.fright > 0.0F), is);
        }
        ball.show(round, is);
        old_ball.place(then.ball);
        old_ball.show(round, past ? was : 0.0F);
        other.stand(visitor.at, visitor.way);
        other.show(book_of(true).at(visitor.walked, visitor.fright > 0.0F), was);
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
                if (future.cut >= 0) { // it is going to tear there
                    const float x = room.left + future.cut * string.apart;
                    dot({ x, now.height(x) }, bad, 20.0F);
                }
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
        maybe.show(book_of(false).pages[6], shows);

        for (size_t i = 0; i < scene.reach.size(); ++i) { // and where one was rubbed out, a hole
            const float left = 1.0F - Kinesis::smoothstep(0.05F, 0.4F, scene.reach[i].load());
            if (left > 0.0F) {
                dot(scene.holes[i], faint(white, 0.6F), 40.0F * left);
                dot(scene.holes[i], glm::vec3(0.004F), 34.0F * left);
            }
        }

        const bool visiting = scene.steering.visitor; // a lamp over the one you are
        const glm::vec2 you = visiting ? visitor.at : now.figure.at;
        dot(you + glm::vec2(0.0F, 2.35F), glm::vec3(scene.steering.fresh > 0.0F ? 1.0F : 0.35F),
            13.0F);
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
        const bool leads = sight.chosen > 0 || scene.steering.of(false);
        return leads && end.time > now.time && glm::distance(end.figure, now.figure.at) > 0.6F;
    }

    void tell(const Scene& scene, int between)
    {
        const auto sight = scene.sight.read();
        const size_t tried = sight ? sight->futures.size() : 0;
        const float far = glm::mix(0.3F, 2.0F, scene.foresight.load());
        panel.say(Turns::THEN, std::format("then: {} a second", 60 / between));
        panel.say(
            Turns::NOW, std::format("now: {} steps", life.steps / life.coarser[scene.coarse]));
        panel.say(Turns::NOT_YET, std::format("not yet: {}, {:.1f} s on", tried, far));
        const double time = scene.now.get().time;
        panel.draw(*turns, life.picture, time, ago(time), scene.gaps);
    }
};
