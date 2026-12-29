#pragma once

#include "MayaFlux/MayaFlux.hpp"

/** The room is 16 wide and 9 high. Two cliffs, and a string from one to the other. */
constexpr struct {
    float wide = 16.0F, high = 9.0F;
    float top = 3.2F; ///< of the cliffs
    float left = 3.0F, right = 13.0F;
} room;

constexpr struct {
    float size = 0.32F;
    float falls = 11.0F;
    float leaves = 8.4F; ///< how fast it comes off whatever it lands on
    float along = 3.4F;
} bouncing;

constexpr struct {
    int points = 161;
    float apart = (room.right - room.left) / (points - 1);
    float weight = 0.12F * apart; ///< of one point
    float waves = 34.0F; ///< how fast they run along it
    float fades = 1.6F;
    float smooths = 12.0F; ///< how soon neighbours stop shaking against each other
    float grip = 500.0F; ///< how hard it pushes back on what is in its way
    float figure = 34.0F; ///< how heavy the figure is on it
    float tears = 0.25F; ///< how far one point may be from the next, where nothing is worn
    float mends = 0.02F; ///< how much of the wear is gone after a second
} string;

/** How a cliff is measured: how much of it there is, and at how many places. */
constexpr struct {
    int wide = 3, columns = 25;
} cliff;

/** How high the ground is on one of the cliffs, above its top. It is painted while you walk on it.
 */
struct Ground {
    std::array<float, cliff.columns> up {};

    [[nodiscard]] float at(float along) const
    {
        const float place = glm::clamp(along / cliff.wide, 0.0F, 1.0F) * (cliff.columns - 1.001F);
        const int i = place;
        return glm::mix(up[i], up[i + 1], place - i);
    }
};

/** What somebody wants to do next. With no pace of its own it strolls on. */
struct Wish {
    float along {}; ///< left is below zero
    bool chosen {}; ///< whether along was asked for
    bool leaps {};
};

/** What reaches the world from outside it. */
struct Outside {
    glm::vec2 hand {};
    bool held {};
    Wish wish;
    float stamp {}, stamp_at {}; ///< of somebody who is not in this world
    float rub {}, rub_at {}; ///< how hard the string is rubbed, and where
};

/**
 * @brief Everything there is at one moment.
 *
 * It is a plain value and owns no clock. Copy it to keep it, or step the copy to see what comes.
 */
struct World {
    std::array<float, string.points> up {}, speed {};
    std::array<float, string.points> worn {}; ///< how thin the string is, from 0 to 1
    int cut { -1 }; ///< the point after which it is torn
    glm::vec2 ball { 2.0F, 7.0F }, ball_goes { bouncing.along, 0.0F };
    float ball_stays { 1.0F / 60.0F }; ///< seconds that one picture of the ball stays up

    struct {
        glm::vec2 at { 13.6F, room.top };
        float way { -1.0F }, rise {}, fright {}, walked {};
        float stays { 1.0F / 12.0F }, left {}; ///< seconds that one drawing stays up
    } figure;

    std::array<Ground, 2> stones; ///< on the cliff to the left, and to the right
    double time {};
    int hits {};
    int landings {}; ///< of the ball
    double landed { -1.0 }; ///< when it last touched something

    /** How high the string or the cliff is at a place. */
    [[nodiscard]] float height(float x) const
    {
        const float along = (x - room.left) / string.apart;
        if (along <= 0.0F) {
            return room.top + stones[0].at(x);
        }
        if (along >= string.points - 1) {
            return room.top + stones[1].at(x - room.right);
        }
        const int i = along;
        return room.top + glm::mix(up[i], up[i + 1], along - i);
    }

    /** False once the string has torn itself apart. */
    [[nodiscard]] bool whole() const
    {
        return cut < 0 && std::ranges::all_of(up, [](float u) { return std::abs(u) < 2.9F; });
    }

    /** Whether it gave way where it was thin, and not because it was stepped too coarsely. */
    [[nodiscard]] bool torn() const { return cut >= 0 && worn[cut] > 0.3F; }

    void step(float passed, const Outside& outside)
    {
        time += passed;
        wear(passed, outside);
        if (figure.left -= passed; figure.left <= 0.0F) {
            figure.left += figure.stays;
            walk(figure.stays, outside.wish);
        }
        move_ball(passed, move_string(passed, outside), outside);
    }

    /** The ball and the figure have met. They part with each other's time. */
    void meet()
    {
        const float beside = glm::clamp(ball.y, figure.at.y + 0.4F, figure.at.y + 1.7F);
        const glm::vec2 off = ball - glm::vec2(figure.at.x, beside);
        if (glm::dot(ball_goes, off) >= 0.0F) {
            return;
        }
        ball_goes = glm::normalize(off + glm::vec2(0.0F, 0.1F)) * bouncing.leaves;
        if (figure.fright > 0.0F) {
            return; // still in the same meeting
        }
        figure.fright = 0.8F;
        figure.rise = 4.2F;
        std::swap(figure.stays, ball_stays);
        figure.left = std::min(figure.left, figure.stays);
        ++hits;
    }

private:
    /** Rubbing makes the string thin in one place, and it mends slowly. Too thin, and it tears. */
    void wear(float passed, const Outside& outside)
    {
        for (int i = 0; i + 1 < string.points; ++i) {
            const float off = room.left + i * string.apart - outside.rub_at;
            const float rubbed = outside.rub * std::exp(-off * off / 0.15F);
            worn[i] = glm::clamp(worn[i] + passed * (rubbed - string.mends), 0.0F, 0.95F);
            if (cut < 0 && std::abs(up[i + 1] - up[i]) > string.tears * (1.0F - worn[i])) {
                cut = i;
            }
        }
    }

    /** How hard one point pulls on the next. */
    [[nodiscard]] float pull(int i) const
    {
        const float slack = cut < 0 ? 1.0F : 0.004F; // in two, nothing is stretched any more
        return i == cut ? 0.0F : slack * (1.0F - 0.6F * worn[i]) * (up[i + 1] - up[i]);
    }

    float move_string(float passed, const Outside& outside)
    {
        constexpr float stiff
            = string.weight * string.waves * string.waves / (string.apart * string.apart);
        const bool on_it = figure.at.y < height(figure.at.x) + 0.1F;
        float lift = 0.0F, before = 0.0F; // before: the speed of the last point, as it was
        for (int i = 1; i + 1 < string.points; ++i) {
            const float x = room.left + i * string.apart;
            float push = stiff * (pull(i) - pull(i - 1));
            if (cut >= 0) { // nothing holds it up any more
                push -= bouncing.falls * string.weight;
            }
            push -= string.fades * string.weight * speed[i];
            push += string.smooths * string.weight * (before - 2.0F * speed[i] + speed[i + 1]);
            before = speed[i];
            if (const float off = x - ball.x; std::abs(off) < bouncing.size) {
                const float under = ball.y - std::sqrt(bouncing.size * bouncing.size - off * off);
                if (const float into = room.top + up[i] - under; into > 0.0F && into < 1.5F) {
                    push -= string.grip * into;
                    lift += string.grip * into;
                }
            }
            if (on_it && std::abs(x - figure.at.x) < 0.25F) {
                push -= 2.0F * string.figure * string.apart;
            }
            if (std::abs(x - outside.stamp_at) < 0.25F) {
                push -= 2.0F * outside.stamp * string.apart;
            }
            speed[i] += passed * push / string.weight;
        }
        for (int i = 1; i + 1 < string.points; ++i) {
            up[i] = glm::clamp(up[i] + passed * speed[i], cut < 0 ? -3.0F : -7.0F, 3.0F);
            speed[i] = glm::clamp(speed[i], -900.0F, 900.0F);
        }
        return lift;
    }

    void move_ball(float passed, float lift, const Outside& outside)
    {
        glm::vec2& go = ball_goes;
        if (outside.held) {
            go += passed * (300.0F * (outside.hand - ball) - 28.0F * go);
        } else {
            go.y -= passed * bouncing.falls;
            go.x += passed * (std::copysign(bouncing.along, go.x) - go.x);
        }
        go.y += passed * lift;
        if (lift > 0.0F && go.y > 0.0F && go.y < bouncing.leaves) {
            go.y += passed * 40.0F; // the string is a little livelier than a real one
            turn_to_figure();
        }
        go = glm::clamp(go, glm::vec2(-14.0F), glm::vec2(14.0F));
        ball += passed * go;

        const bool over_cliff = ball.x < room.left || ball.x > room.right;
        if (const float low = (over_cliff ? height(ball.x) : 0.0F) + bouncing.size; ball.y < low) {
            ball.y = low;
            go.y = bouncing.leaves;
            turn_to_figure();
        }
        const float side = room.wide - bouncing.size;
        if (ball.x < bouncing.size || ball.x > side) {
            go.x = std::copysign(go.x, ball.x > side ? -1.0F : 1.0F);
        }
        ball.x = glm::clamp(ball.x, bouncing.size, side);
        if (ball.y > room.high) {
            go.y = -std::abs(go.y);
        }
    }

    /** Whatever the ball leaves, it leaves towards the figure. */
    void turn_to_figure()
    {
        if (time - landed > 0.3) {
            ++landings;
        }
        landed = time;
        if (const float away = figure.at.x - ball.x; std::abs(away) > 1.5F) {
            ball_goes.x = std::copysign(ball_goes.x, away);
        }
    }

    void walk(float passed, const Wish& wish)
    {
        const bool standing = figure.at.y < height(figure.at.x) + 0.06F;
        figure.fright = std::max(figure.fright - passed, 0.0F);
        float along = 1.5F * figure.way;
        if (figure.fright == 0.0F) {
            if (wish.chosen) {
                along = wish.along;
                figure.way = along == 0.0F ? figure.way : Kinesis::sign_nonzero(along);
            }
            if (wish.leaps && standing) {
                figure.rise = 7.0F;
            }
        }
        figure.at.x += passed * along;
        figure.walked += passed * std::abs(along);
        if (figure.at.x < 1.0F || figure.at.x > room.wide - 1.0F) {
            figure.way = figure.at.x < 1.0F ? 1.0F : -1.0F;
            figure.at.x = glm::clamp(figure.at.x, 1.0F, room.wide - 1.0F);
        }
        figure.rise -= passed * bouncing.falls;
        figure.at.y += passed * figure.rise;
        if (const float under = height(figure.at.x); figure.at.y < under + 0.05F) {
            figure.at.y = under;
            figure.rise = 0.0F;
        }
    }
};

/**
 * @brief Puts a ball and a figure into a Fabric, where they find each other.
 *
 * The same two live in the present and in every future. What differs is who is told that they met.
 */
inline void inhabit(Nexus::Fabric& fabric, std::function<World()> world, std::function<void()> met)
{
    auto ball = std::make_shared<Nexus::Emitter>([](const Nexus::InfluenceContext&) { });
    fabric.wire(ball).position_from([world] { return glm::vec3(world().ball, 0.0F); }).finalise();

    auto figure = std::make_shared<Nexus::Agent>(
        1.0F,
        [met](const Nexus::PerceptionContext& near) {
            if (near.spatial_results.size() > 1) { // the first is itself
                met();
            }
        },
        [](const Nexus::InfluenceContext&) { });
    fabric.wire(figure)
        .position_from(
            [world] { return glm::vec3(world().figure.at + glm::vec2(0.0F, 0.9F), 0.0F); })
        .finalise();
}

/** One thing that may happen: a world and a Fabric of its own, and the places passed on the way. */
struct Future {
    struct Place {
        double time;
        glm::vec2 ball, figure;
    };

    World world;
    std::shared_ptr<Nexus::Fabric> fabric;

    explicit Future(std::shared_ptr<Nexus::Fabric> own)
        : fabric(std::move(own))
    {
        inhabit(*fabric, [this] { return world; }, [this] { world.meet(); });
    }

    /** Runs from a moment, as fast as it can. Returns when the two meet, or nothing. */
    std::optional<double> run(
        const World& from, const Outside& outside, float seconds, std::vector<Place>& places)
    {
        constexpr int steps = 1200, looks = 60; // a second
        world = from;
        const int all = seconds * steps;
        for (int i = 1; i <= all; ++i) {
            world.step(1.0F / steps, outside);
            if (i % (steps / looks) == 0) {
                fabric->commit();
            }
            if (i % (steps / 12) == 0) {
                places.push_back({ world.time, world.ball, world.figure.at });
            }
            if (world.hits > from.hits) {
                return world.time;
            }
            if (world.cut >= 0) {
                break; // nobody knows what comes after that
            }
        }
        return std::nullopt;
    }
};

/** What a look ahead came back with. */
struct Foresight {
    struct Seen {
        Wish wish;
        std::vector<Future::Place> places;
        std::optional<double> hit; ///< when the two meet
        int cut { -1 }; ///< where the string is going to tear
    };
    std::vector<Seen> futures;
    size_t chosen {};
    World from; ///< where all of them set out
};

/** What the figure could do. With a hand on it, the first is what the hand is doing. */
inline std::array<Wish, 5> choices(const World& from, const std::optional<Wish>& steered)
{
    const Wish leap { .leaps = true }, wait { .chosen = true };
    if (steered) {
        const float other = steered->along == 0.0F ? 3.4F * from.figure.way : -steered->along;
        return { *steered, wait, Wish { .along = other, .chosen = true },
            Wish { steered->along, true, true },
            Wish { .along = other, .chosen = true, .leaps = true } };
    }
    return { Wish {}, wait, Wish { .along = -3.4F, .chosen = true },
        Wish { .along = 3.4F, .chosen = true }, leap };
}

/**
 * @brief Runs one future for each thing the figure could do, and picks the one it likes best.
 * @param before the one it picked last, which it would rather keep to
 * @param rubbed where a hand is at work on the string, in every future as well
 * @param reach how many seconds of each can be seen. What lies beyond is taken to be safe.
 */
inline Foresight look_ahead(std::span<const std::unique_ptr<Future>> futures, const World& from,
    std::span<const float> reach, size_t before, const glm::vec2& rubbed = {},
    const std::optional<Wish>& steered = {})
{
    const auto wishes = choices(from, steered);
    Foresight sight;
    sight.from = from;
    double best = -1.0;
    for (size_t i = 0; i < futures.size(); ++i) {
        Foresight::Seen seen { .wish = wishes[i] };
        const Outside outside { .wish = seen.wish, .rub = rubbed.x, .rub_at = rubbed.y };
        seen.hit = futures[i]->run(from, outside, reach[i], seen.places);
        seen.cut = futures[i]->world.torn() ? futures[i]->world.cut : -1;
        const double safe = seen.hit ? *seen.hit - from.time : 10.0;
        const double like = safe + (i == 0 ? 0.3 : 0.0) + (i == before ? 0.15 : 0.0);
        if (like > best && !steered) {
            best = like;
            sight.chosen = i;
        }
        sight.futures.push_back(std::move(seen));
    }
    return sight;
}

/** Brings an earlier moment up to a later time, much faster than it first went by. */
inline World catch_up(World world, double until)
{
    while (world.time < until) {
        world.step(1.0F / 2400.0F, {});
    }
    return world;
}
