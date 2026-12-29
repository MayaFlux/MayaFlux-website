#pragma once

#include "readers.hpp"

/** @brief A stroke somebody makes: from where, by which way, and how long they take. */
struct Gesture {
    std::array<glm::vec2, 4> by;
    double seconds { 3.0 };
};

/** @brief The hand with the brush, yours or that of the piece. */
struct Hand {
    Readers& on;
    glm::vec2 at {};
    bool down {};
    int who {}, word {}; ///< the paint that is on the brush
    std::vector<glm::vec2> path;
    double since {}; ///< seconds on this syllable
    float gone {};
    std::optional<Gesture> makes; ///< by itself
    double made {};

    explicit Hand(Readers& readers)
        : on(readers)
    {
    }

    /** @brief Takes up the paint that is there, or goes on with what is on the brush. */
    void press(glm::vec2 where)
    {
        if (!on.canvas.words) {
            return;
        }
        float nearest = brush.reach;
        for (int voice = 0; voice < painting.voices; ++voice) {
            for (int i = 0; i < painting.words; ++i) {
                for (const auto& point : on.canvas.lines[voice][i].path) {
                    if (glm::distance(point, where) < nearest) {
                        nearest = glm::distance(point, where);
                        who = voice;
                        word = i;
                    }
                }
            }
        }
        at = where;
        down = true;
        on.canvas.lines[who][word].order = ++on.canvas.orders;
        begin();
        on.taken = who;
    }

    void move(glm::vec2 where)
    {
        if (!down) {
            at = where;
            return;
        }
        const auto moved = where - at;
        const float far = glm::length(moved);
        if (far < 0.004F) {
            return;
        }
        const auto& partials = painting.all[who].partials;
        on.canvas.smear(who, at, moved, on.canvas.low * partials[word % partials.size()]);
        at = where;
        gone += far;
        path.push_back(at);
        on.hand_x = at.x;
        on.hand_y = at.y;
        on.bends = std::clamp(0.9 * (at.y - path.front().y), -0.5, 0.5);
        if (gone > brush.each) { // on to the next syllable
            on.canvas.paint(who, word, path, since);
            word = (word + 1) % painting.words;
            on.canvas.lines[who][word].order = ++on.canvas.orders;
            begin();
        }
    }

    void release()
    {
        if (down && path.size() > 1) {
            on.canvas.paint(who, word, path, since);
            word = (word + 1) % painting.words;
        }
        down = false;
        on.taken = -1;
    }

    /** @brief What was painted there goes home at once. */
    void rub(glm::vec2 where)
    {
        for (int voice = 0; voice < painting.voices; ++voice) {
            for (int i = 0; i < painting.words; ++i) {
                const auto& dab = on.canvas.lines[voice][i];
                const auto near
                    = [where](auto& p) { return glm::distance(p, where) < brush.reach; };
                if (dab.painted && std::ranges::any_of(dab.path, near)) {
                    on.canvas.goes_home(voice, i);
                }
            }
        }
    }

    void make(const Gesture& gesture)
    {
        release();
        makes = gesture;
        made = 0.0;
        press(gesture.by.front());
    }

    /** @brief Leaves a gesture that is not finished. */
    void stops()
    {
        if (makes) {
            makes.reset();
            release();
        }
    }

    void moment(float step)
    {
        if (makes) {
            made += step;
            // It begins and ends slowly, as a hand does.
            const float t = Kinesis::smoothstep(0.0, makes->seconds, made);
            move(::along(makes->by, t));
            if (made >= makes->seconds) {
                stops();
            }
        }
        if (down) {
            since += step;
            if (path.size() > 1) { // it is there while it is painted
                auto& dab = on.canvas.lines[who][word];
                dab.path = evenly(path);
                dab.width = brush.slow;
                dab.painted = true;
            }
        }
        on.canvas.dries(step);
    }

private:
    void begin()
    {
        path.assign(1, at);
        since = 0.0;
        gone = 0.0F;
        on.bends = 0.0;
        on.hand_x = at.x;
        on.hand_y = at.y;
        on.drawing = word;
    }
};

/** @brief What is painted when nobody does. */
inline void write_score(Kriya::EventChain& score, Hand& hand)
{
    auto& on = hand.on;
    const auto sings = [&on](std::initializer_list<int> all) {
        return [&on, now = std::vector<int>(all)] {
            for (int who = 0; who < painting.voices; ++who) {
                on.sings[who] = std::ranges::contains(now, who);
            }
        };
    };
    const auto paint = [&](const Gesture& gesture, double rest) {
        score.then([&hand, gesture] { hand.make(gesture); });
        score.when([&hand] { return !hand.makes; }, {}).wait(rest);
    };
    const auto rests = [&on](double much) { return [&on, much] { on.rests = much; }; };

    // One reads. A word of it is drawn out, as slowly as can be, and from then on it is there.
    score.then(rests(1.0)).then(sings({ 0 })).wait(5.0);
    paint({ { { { -1.02F, 0.72F }, { -0.55F, 0.98F }, { 0.10F, 0.10F }, { 0.92F, 0.22F } } }, 7.0 },
        5.0);

    // A second one, and a third, each taken somewhere else.
    score.then(sings({ 0, 2 })).wait(2.5);
    paint({ { { { -0.62F, -0.56F }, { -0.90F, 0.20F }, { -1.30F, 0.45F }, { -1.52F, -0.30F } } },
              5.5 },
        3.0);
    score.then(sings({ 0, 2, 3 })).then(rests(1.6));
    paint({ { { { 1.24F, -0.06F }, { 0.60F, -0.95F }, { -0.40F, -0.98F }, { -1.45F, -0.88F } } },
              4.0 },
        3.0);

    // Quick ones, right across everybody, who are dragged along and come into its key.
    score.then(sings({ 0, 1, 2, 3, 4 })).then(rests(2.4)).wait(1.5);
    paint(
        { { { { 0.10F, 0.62F }, { -0.40F, -0.60F }, { 0.60F, -0.90F }, { 0.98F, 0.86F } } }, 2.2 },
        1.0);
    paint({ { { { 0.24F, -0.02F }, { -0.70F, 0.60F }, { -1.10F, -0.50F }, { 1.40F, -0.60F } } },
              1.8 },
        0.8);
    paint({ { { { 1.10F, 0.72F }, { 0.30F, 0.10F }, { -0.40F, 0.95F }, { -1.50F, 0.62F } } }, 1.5 },
        5.0);

    // Then only what is left of two, and one line through all of the picture.
    score.then(sings({ 1, 4 })).then(rests(3.2)).wait(8.0);
    paint({ { { { 0.62F, -0.24F }, { 1.30F, 0.90F }, { -0.90F, 0.75F }, { -0.85F, -0.80F } } },
              12.0 },
        2.0);

    // It is worn off by being said, until the first one reads again.
    score.then(rests(0.6)).then(sings({ 4, 1 })).wait(9.0).then(sings({ 4 })).wait(6.0);
    score.then(sings({})).wait(2.0);
    score.then([&hand] {
        for (int who = 0; who < painting.voices; ++who) {
            for (int at = 0; at < painting.words; ++at) {
                hand.on.canvas.goes_home(who, at);
            }
        }
    });
    score.wait(1.5).then(sings({ 0 })).wait(6.0).then(sings({})).wait(2.5);
}
