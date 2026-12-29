#pragma once

#include "MayaFlux/MayaFlux.hpp"

/** The room is 16 wide and 9 high. Two cliffs, and a string from one to the other. */
constexpr struct {
    float wide = 16.0F, high = 9.0F;
    float top = 3.4F; ///< of the cliffs
    float left = 3.0F, right = 13.0F;
    float falls = 11.0F; ///< everything in it
} room;

constexpr struct {
    int points = 161;
    float apart = (room.right - room.left) / (points - 1);
    float weight = 0.12F * apart; ///< of one point
    float waves = 34.0F; ///< how fast they run along it
    float fades = 1.6F;
    float smooths = 12.0F; ///< how soon neighbours stop shaking against each other
    float grip = 500.0F; ///< how hard it pushes back on what is in its way
    float person = 34.0F; ///< how heavy a person is on it
    float holds = 1.9F; ///< how far down it can be pushed before it snaps
} string;

/** What somebody wants to do next. */
struct Wish {
    float along {}; ///< left is below zero
    bool leaps {};
};

/** What reaches the world from outside it. */
struct Outside {
    Wish wish;
    float echo_at {}, echo_weight {}; ///< of the one who is you, a while ago
};

/**
 * @brief Everything there is at one moment.
 *
 * It is a plain value and owns no clock. Copy it to keep it, or step the copy to see what comes.
 */
struct World {
    std::array<float, string.points> up {}, speed {};
    int cut { -1 }; ///< the point after which the string is in two

    struct {
        glm::vec2 at { -50.0F }, goes {};
        float size { 0.32F }, heavy { 1.0F };
        bool here {};
    } ball;

    struct {
        glm::vec2 at { 4.2F, room.top };
        float way { 1.0F }, rise {}, walked {};
        float down {}, thrown {}; ///< seconds until it is up again, and which way it was sent
    } person;

    double time {};
    int hits {};

    /** How high the string or the cliff is at a place. */
    [[nodiscard]] float height(float x) const
    {
        const float along = (x - room.left) / string.apart;
        if (along <= 0.0F || along >= string.points - 1) {
            return room.top;
        }
        const int i = along;
        return room.top + glm::mix(up[i], up[i + 1], along - i);
    }

    /** What a person can stand on there. A broken string holds nobody. */
    [[nodiscard]] float ground(float x) const
    {
        return cut >= 0 && x > room.left && x < room.right ? -20.0F : height(x);
    }

    [[nodiscard]] bool standing() const { return person.at.y < ground(person.at.x) + 0.06F; }
    [[nodiscard]] bool lost() const { return person.at.y < 0.4F; }

    /** Sends a ball from a side of the room, so that it is at a place after some seconds. */
    void send_ball(const glm::vec2& to, float seconds, bool heavy)
    {
        ball.at = { to.x > 0.5F * room.wide ? -0.8F : room.wide + 0.8F, 6.6F };
        ball.goes = (to - ball.at) / seconds + glm::vec2(0.0F, 0.5F * room.falls * seconds);
        ball.size = heavy ? 0.75F : 0.32F;
        ball.heavy = heavy ? 90.0F : 1.0F;
        ball.here = true;
    }

    /** The ball and the person have met. */
    void meet()
    {
        const float beside = glm::clamp(ball.at.y, person.at.y + 0.4F, person.at.y + 1.7F);
        const glm::vec2 off = ball.at - glm::vec2(person.at.x, beside);
        if (!ball.here || ball.heavy > 1.0F || person.down > 0.0F
            || glm::dot(ball.goes, off) >= 0.0F) {
            return;
        }
        person.thrown = ball.goes.x > 0.0F ? 5.5F : -5.5F;
        person.rise = 5.0F;
        person.down = 1.3F;
        ball.goes = glm::normalize(off + glm::vec2(0.0F, 0.4F)) * 6.0F;
        ++hits;
    }

    /** Somebody has come down on the string at a place. */
    void thump(float x, float how_fast)
    {
        for (int i = 1; i + 1 < string.points; ++i) {
            if (std::abs(room.left + i * string.apart - x) < 0.35F) {
                speed[i] += how_fast;
            }
        }
    }

    void step(float passed, const Outside& outside)
    {
        time += passed;
        move_ball(passed, move_string(passed, outside));
        walk(passed, outside.wish);
    }

private:
    float move_string(float passed, const Outside& outside)
    {
        const float pull = cut < 0 ? 1.0F : 0.004F; // nothing is stretched any more
        const float stiff
            = pull * string.weight * string.waves * string.waves / (string.apart * string.apart);
        const bool on_it = standing();
        float lift = 0.0F, before = 0.0F; // before: the speed of the last point, as it was
        for (int i = 1; i + 1 < string.points; ++i) {
            const float x = room.left + i * string.apart;
            float push = i - 1 == cut ? 0.0F : stiff * (up[i - 1] - up[i]);
            push += i == cut ? 0.0F : stiff * (up[i + 1] - up[i]);
            push -= cut < 0 ? 0.0F : string.weight * room.falls;
            push -= string.fades * string.weight * speed[i];
            push += string.smooths * string.weight * (before - 2.0F * speed[i] + speed[i + 1]);
            before = speed[i];
            if (const float off = x - ball.at.x; ball.here && std::abs(off) < ball.size) {
                const float under = ball.at.y - std::sqrt(ball.size * ball.size - off * off);
                if (const float into = room.top + up[i] - under; into > 0.0F && into < 1.5F) {
                    push -= string.grip * into;
                    lift += string.grip * into;
                }
            }
            if (on_it && std::abs(x - person.at.x) < 0.25F) {
                push -= 2.0F * string.person * string.apart;
            }
            if (std::abs(x - outside.echo_at) < 0.25F) {
                push -= 2.0F * outside.echo_weight * string.apart;
            }
            speed[i] = glm::clamp(speed[i] + passed * push / string.weight, -60.0F, 60.0F);
        }
        for (int i = 1; i + 1 < string.points; ++i) {
            up[i] = std::max(up[i] + passed * speed[i], -7.0F);
        }
        if (cut < 0) {
            const auto lowest = std::ranges::min_element(up);
            if (*lowest < -string.holds) {
                cut = lowest - up.begin();
            }
        }
        return lift;
    }

    void move_ball(float passed, float lift)
    {
        if (!ball.here) {
            return;
        }
        ball.goes.y += passed * (lift / ball.heavy - room.falls);
        ball.at += passed * ball.goes;
        const bool over_cliff = ball.at.x < room.left || ball.at.x > room.right;
        if (over_cliff && ball.at.y < room.top + ball.size && ball.goes.y < 0.0F
            && ball.at.y > room.top - 0.5F) {
            ball.goes.y *= -0.7F;
        }
        if (ball.at.y < -2.0F || ball.at.x < -1.5F || ball.at.x > room.wide + 1.5F) {
            ball.here = false;
            ball.at = glm::vec2(-50.0F);
        }
    }

    void walk(float passed, const Wish& wish)
    {
        const bool stands = standing();
        float along = wish.along;
        if (person.down > 0.0F) {
            person.down -= passed;
            along = stands ? 0.0F : person.thrown;
        } else {
            person.way = along == 0.0F ? person.way : Kinesis::sign_nonzero(along);
            person.walked += passed * std::abs(along);
            if (wish.leaps && stands) {
                person.rise = 7.4F;
            }
        }
        person.at.x = glm::clamp(person.at.x + passed * along, 1.0F, room.wide - 1.0F);
        if (cut >= 0 && person.at.y < room.top - 0.1F) { // the cliffs have sides
            person.at.x = glm::clamp(person.at.x, room.left + 0.3F, room.right - 0.3F);
        }
        person.rise -= passed * room.falls;
        person.at.y += passed * person.rise;
        if (const float under = ground(person.at.x);
            person.at.y < under + 0.01F && person.rise <= speed_at(person.at.x) + 0.01F) {
            if (person.rise < -3.0F) {
                thump(person.at.x, 0.7F * person.rise);
            }
            person.at.y = under;
            person.rise = 0.0F;
        }
    }

    [[nodiscard]] float speed_at(float x) const
    {
        const int i = glm::clamp((x - room.left) / string.apart, 0.0F, string.points - 1.0F);
        return std::max(speed[i], 0.0F);
    }
};

/**
 * @brief Puts the ball and the person into a Fabric, where they find each other.
 *
 * The same two live in the present and in every future. What differs is who is told that they met.
 */
inline void inhabit(Nexus::Fabric& fabric, std::function<World()> world, std::function<void()> met)
{
    auto ball = std::make_shared<Nexus::Emitter>([](const Nexus::InfluenceContext&) { });
    fabric.wire(ball)
        .position_from([world] { return glm::vec3(world().ball.at, 0.0F); })
        .finalise();

    auto person = std::make_shared<Nexus::Agent>(
        1.0F,
        [met](const Nexus::PerceptionContext& near) {
            if (near.spatial_results.size() > 1) { // the first is itself
                met();
            }
        },
        [](const Nexus::InfluenceContext&) { });
    fabric.wire(person)
        .position_from(
            [world] { return glm::vec3(world().person.at + glm::vec2(0.0F, 0.9F), 0.0F); })
        .finalise();
}

/** What became of one thing you could do, and every place on the way to it. */
struct Outcome {
    struct Place {
        glm::vec2 person, ball;
        float way, walked;
        bool down;
    };
    Wish wish;
    std::vector<Place> places; ///< thirty to a second
    std::vector<std::pair<std::array<float, string.points>, int>>
        strings; ///< how it lies, and where it is cut
    std::optional<double> hit; ///< seconds until the ball meets you
    bool fell {};
    [[nodiscard]] bool good() const { return !hit && !fell; }
};

/** A world and a Fabric of its own, that run on from the present as fast as they can. */
struct Future {
    World world;
    std::shared_ptr<Nexus::Fabric> fabric;

    explicit Future(std::shared_ptr<Nexus::Fabric> own)
        : fabric(std::move(own))
    {
        inhabit(*fabric, [this] { return world; }, [this] { world.meet(); });
    }

    Outcome run(const World& from, Outside outside, float seconds)
    {
        constexpr int steps = 1200; // a second
        Outcome outcome { .wish = outside.wish };
        world = from;
        const int all = seconds * steps;
        for (int i = 1; i <= all; ++i) {
            outside.wish.leaps = outcome.wish.leaps && i < steps / 5;
            world.step(1.0F / steps, outside);
            if (i % (steps / 60) == 0) {
                fabric->commit();
            }
            if (world.hits > from.hits && !outcome.hit) {
                outcome.hit = world.time - from.time;
            }
            if (i % (steps / 30) == 0) {
                const auto& p = world.person;
                outcome.places.push_back({ p.at, world.ball.at, p.way, p.walked, p.down > 0.0F });
                outcome.strings.emplace_back(world.up, world.cut);
            }
        }
        outcome.fell = world.cut >= 0 && world.person.at.y < room.top - 0.5F;
        return outcome;
    }
};
