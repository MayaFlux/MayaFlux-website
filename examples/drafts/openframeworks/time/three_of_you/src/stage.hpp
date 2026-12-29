#pragma once

#include "drawing.hpp"
#include "scene.hpp"
#include "voice.hpp"

/** The colours of the strings. */
constexpr struct {
    glm::vec3 warm { 1.0F, 0.62F, 0.22F };
    glm::vec3 cool { 0.12F, 0.20F, 0.42F };
} tint;

/** The same person in another light. */
inline Book in_light(Book book, const glm::vec3& light, float solid)
{
    for (Picture& page : book.pages) {
        page = seen_as(std::move(page), light, 0.6F, solid);
    }
    return book;
}

/** Everything that is seen, drawn sixty times a second from what the others have left in the scene.
 */
struct Stage {
    /** You, the one you were, the ones you could be and the ones who did not make it. */
    struct {
        Book you { { 0.88F, 0.38F, 0.22F }, { 0.25F, 0.58F, 0.64F } };
        Book were = in_light(you, { 0.45F, 0.62F, 1.0F }, 0.62F);
        Book could_be = in_light(you, { 1.0F, 1.0F, 0.95F }, 0.85F);
        Book lost = in_light(you, { 1.0F, 0.16F, 0.12F }, 0.85F);
    } books;

    Picture evening = draw_evening(), round = draw_ball();
    Picture dark_round = seen_as(round, { 0.10F, 0.09F, 0.13F }, 0.8F, 1.0F);
    Picture night { 4, 4, [](glm::vec2) { return glm::vec4(0.02F, 0.02F, 0.05F, 1.0F); } };
    std::array<Picture, 3> keys { draw_key({ 0, 1 }), draw_key({ -1, 0 }), draw_key({ 1, 0 }) };

    Hung sky, was, person, ball, veil;
    std::vector<Hung> ghosts, ghost_balls, caps;
    Path old_string, one_part, other_part, comes_one, comes_other;
    Voice voice { 220.0F, { 0, 1 } };

    Echo echo;
    bool rescuing {};
    float rescue {}, dark {}; ///< how far each has come, from 0 to 1

    /** The last look ahead: how long it has been shown, and what was chosen. */
    struct {
        int number {}, chosen { -1 };
        float shown { 99.0F }, since_choice {};
        std::array<bool, 4> told {};
    } look;
    std::array<bool, 3> used {}; ///< which keys you have found

    explicit Stage(const std::shared_ptr<Core::Window>& window)
        : sky(evening, { room.wide, room.high }, window, 0)
        , was(books.were.pages[0], { sheet.wide, sheet.high }, window, 2)
        , person(books.you.pages[0], { sheet.wide, sheet.high }, window, 5)
        , ball(round, glm::vec2(0.64F), window, 6)
        , veil(night, { room.wide, room.high }, window, 8)
        , old_string(draw_line(window, 1))
        , one_part(draw_line(window, 3))
        , other_part(draw_line(window, 4))
        , comes_one(draw_line(window, 9))
        , comes_other(draw_line(window, 9))
    {
        sky.show(evening, 1.0F);
        for (int i = 0; i < 4; ++i) {
            ghost_balls.emplace_back(round, glm::vec2(0.64F), window, 9);
            ghosts.emplace_back(books.could_be.pages[0], glm::vec2(1.0F), window, 10 + i);
        }
        for (const Picture& key : keys) {
            caps.emplace_back(key, glm::vec2(0.62F), window, 15);
        }
    }

    void picture(Scene& scene)
    {
        const World now = scene.now.get();
        const bool touched = scene.left || scene.right || scene.up;
        scene.idle = touched ? 0.0F : scene.idle + life.picture;
        used = { used[0] || scene.up, used[1] || scene.left, used[2] || scene.right };

        echo.follow(scene, now, life.picture);
        rescue = rescuing ? std::min(rescue + life.picture / 1.2F, 1.0F) : 0.0F;
        dark = Kinesis::damp(dark, scene.still ? 0.5F : 0.0F, 0.12F, life.picture);
        veil.show(night, dark);

        draw_people(now);
        draw_string(now);
        const auto outcomes = scene.outcomes.read();
        if (look.number != scene.looks) {
            look = { .number = scene.looks, .shown = 0.0F };
        }
        look.shown += life.picture;
        const bool ahead = outcomes && look.shown < 60.0F;
        draw_break(ahead && scene.still ? &*outcomes : nullptr);
        if (ahead) {
            choose(scene, *outcomes, now.time);
            draw_ghosts(*outcomes, now.ball);
        } else {
            draw_keys(now.person.at);
        }
        voice.hear(now, scene.still ? 0.0 : 1.0);
    }

private:
    void draw_people(const World& now)
    {
        const float becomes = Kinesis::smoothstep(0.2F, 0.9F, rescue); // the one you were is you
        const auto& past = echo.then.person;
        was.stand(echo.stands, past.way);
        was.show(books.were.at(past.walked, past.down > 0.0F), echo.solid * (1.0F - becomes));

        const auto& you = rescuing ? past : now.person;
        const bool falls = now.cut >= 0 && you.at.y < room.top;
        person.stand(rescuing ? echo.stands : you.at, you.way);
        person.show(books.you.at(you.walked, !rescuing && (you.down > 0.0F || falls)),
            rescuing ? becomes : 1.0F);

        ball.spread(glm::vec2(2.0F * now.ball.size));
        ball.place(now.ball.at);
        ball.show(now.ball.heavy > 1.0F ? dark_round : round, now.ball.here ? 1.0F : 0.0F);
    }

    void draw_string(const World& now)
    {
        const bool broken = now.cut >= 0, gone = rescue > 0.5F;
        const int cut = broken ? now.cut + 1 : string.points;
        lay(one_part, now.up, 0, gone ? 0 : cut, tint.warm);
        lay(other_part, now.up, gone ? string.points : cut, string.points, tint.warm);

        const float becomes = Kinesis::smoothstep(0.2F, 0.9F, rescue);
        lay(old_string, echo.then.up, 0, broken ? string.points : 0,
            glm::mix(tint.cool, tint.warm, becomes));
    }

    /** When nothing can be done about it, shows how the string is going to break. */
    void draw_break(const std::vector<Outcome>* outcomes)
    {
        const bool lost = outcomes && std::ranges::none_of(*outcomes, &Outcome::good);
        if (!lost) {
            lay(comes_one, {}, 0, 0, tint.warm);
            lay(comes_other, {}, 0, 0, tint.warm);
            return;
        }
        const auto& strings = outcomes->front().strings;
        const size_t moment = 30.0F * look.shown;
        const auto& [up, cut] = strings[std::min(moment, strings.size() - 1)];
        const glm::vec3 red(0.9F, 0.10F, 0.07F);
        lay(comes_one, up, 0, cut < 0 ? 0 : cut + 1, red);
        lay(comes_other, up, cut < 0 ? string.points : cut + 1, string.points, red);
    }

    /** Takes a key, or a way out when none is pressed, and lets the present go on. */
    void choose(Scene& scene, const std::vector<Outcome>& outcomes, double time)
    {
        look.since_choice = look.chosen < 0 ? 0.0F : look.since_choice + life.picture;
        if (!scene.still || look.chosen >= 0 || rescuing) {
            return;
        }
        const auto way_out = std::ranges::find_if(outcomes, &Outcome::good);
        const bool can_choose = way_out != outcomes.end();
        const float seen = look.number < 3 ? 1.3F : 0.4F; // the first ones before a key counts
        if (can_choose && !scene.choosing && look.shown > seen) {
            scene.choice = -1;
            scene.choosing = true;
        }

        int choice = scene.choosing ? scene.choice.load() : -1;
        if (choice < 0 && look.shown > (can_choose ? 4.2F : 1.9F)) {
            choice = can_choose ? way_out - outcomes.begin() : 0;
        }
        if (choice >= 0) {
            look.chosen = choice;
            scene.choosing = false;
            scene.follow.set({ outcomes[choice].wish, time, time + 1.1 });
            scene.still = false;
        }
    }

    void draw_ghosts(const std::vector<Outcome>& outcomes, const auto& real_ball)
    {
        const bool heavy = real_ball.heavy > 1.0F;
        const size_t moment = 30.0F * look.shown;
        for (int i = 0; i < 4; ++i) {
            const Outcome& outcome = outcomes[i];
            const auto& place = outcome.places[std::min(moment, outcome.places.size() - 1)];
            const bool falls = outcome.fell && place.person.y < room.top - 0.7F;
            const bool bad = place.down || falls;
            const float leaves = (i == look.chosen ? 1.0F : 4.0F) * look.since_choice;
            const float solid = std::min(4.0F * look.shown, 1.0F) * std::max(1.0F - leaves, 0.0F);

            ghosts[i].stand(place.person, place.way);
            ghosts[i].show((bad ? books.lost : books.could_be).at(place.walked, bad), solid);
            ghost_balls[i].spread(glm::vec2(2.0F * real_ball.size));
            ghost_balls[i].place(place.ball);
            ghost_balls[i].show(round, heavy && i > 0 ? 0.0F : 0.4F * solid);
            if (bad && !look.told[i]) {
                look.told[i] = true;
                note(150.0F, 0.10, 0.12);
            }
            if (i > 0) { // up, left and right are keys 0, 1 and 2
                caps[i % 3].place(place.person + glm::vec2(0.0F, 2.75F));
                caps[i % 3].show(keys[i % 3], outcome.good() ? solid : 0.3F * solid);
            }
        }
        if (look.chosen >= 0 && look.since_choice > 1.2F) {
            look.shown = 99.0F;
        }
    }

    /** The keys float over you until each has been used once. */
    void draw_keys(const glm::vec2& at)
    {
        const std::array<glm::vec2, 3> spots { glm::vec2(0.0F, 3.55F), { -0.75F, 2.85F },
            { 0.75F, 2.85F } };
        for (int i = 0; i < 3; ++i) {
            caps[i].place(at + spots[i]);
            caps[i].show(keys[i], used[i] ? 0.0F : 0.9F);
        }
    }
};
