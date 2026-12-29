#pragma once

#include "world.hpp"

constexpr struct {
    int steps = 4800; ///< a second
    double ago = 3.0; ///< seconds from you to the one you were
    float before = 0.9F; ///< seconds before the ball reaches you, when everything stops
    float picture = 1.0F / 60.0F; ///< seconds from one picture to the next
} life;

/** The newest value of something that is written at one place and read at many. */
template <typename T> struct Shown {
    void set(const T& next)
    {
        const Memory::SeqlockWriteGuard guard(lock);
        value = next;
    }

    [[nodiscard]] T get() const
    {
        T copy;
        uint32_t seen;
        do {
            seen = lock.read_begin();
            copy = value;
        } while (lock.read_retry(seen));
        return copy;
    }

    Memory::Seqlock lock;
    T value {};
};

/** A choice that is being carried out. */
struct Follow {
    Wish wish;
    double from { -1.0 }, until { -1.0 };
};

/** What the clocks have in common: whoever knows something new leaves it here. */
struct Scene {
    enum Ball : uint8_t { NONE, LIGHT, HEAVY };

    Shown<World> now, spare;
    Shown<Follow> follow;
    std::atomic<bool> still { false }, take_over { false }, met { false };
    std::atomic<Ball> send { NONE };

    std::atomic<float> echo_at { 0.0F }, echo_weight { 0.0F }; ///< of the one you were
    std::atomic<bool> echo_lands { false };

    std::atomic<bool> left { false }, right { false }, up { false };
    std::atomic<float> idle { 0.0F }; ///< seconds since a key was used
    std::atomic<int> choice { -1 };
    std::atomic<bool> choosing { false };

    std::vector<std::unique_ptr<Future>> futures;
    Memory::SnapshotCell<std::vector<Outcome>> outcomes;
    std::atomic<int> looks { 0 };

    /** What you want: what you chose, or what the keys say, or a stroll when nobody is there. */
    [[nodiscard]] Wish wish(const World& world) const
    {
        if (const Follow f = follow.get(); world.time < f.until) {
            return { f.wish.along, f.wish.leaps && world.time < f.from + 0.2 };
        }
        if (idle > 3.0F) {
            const float x = world.person.at.x;
            const float way = x < 4.5F ? 1.0F : x > 11.5F ? -1.0F : world.person.way;
            return { 1.7F * way, std::fmod(world.time, 4.0) < 0.05 };
        }
        const int way = right - left;
        return { 2.8F * way, up };
    }

    /** Whether nothing is going on, so that something new may come. */
    [[nodiscard]] bool clear() const
    {
        const World world = now.get();
        return !still && !world.ball.here && world.cut < 0 && world.person.down <= 0.0F;
    }
};

/** Sends a ball at the person, or a heavy one at the string beside them. */
inline void throw_ball(World& world, const Wish& wish, bool heavy)
{
    constexpr float seconds = 1.7F;
    const glm::vec2 at = world.person.at;
    const float there = glm::clamp(at.x + seconds * wish.along, 1.0F, room.wide - 1.0F);
    const float beside = at.x + (at.x > 8.0F ? -1.6F : 1.6F);
    world.send_ball(
        heavy ? glm::vec2(beside, room.top) : glm::vec2(there, at.y + 0.9F), seconds, heavy);
}

/** The present: stepped on the clock of the sound, unless it has been stopped. */
inline auto live(Scene& scene)
{
    return [&scene, world = World {}, count = 0]() mutable {
        if (scene.take_over.exchange(false)) {
            world = scene.spare.get();
        }
        if (!scene.still) {
            const Wish wish = scene.wish(world);
            if (const auto ball = scene.send.exchange(Scene::NONE); ball != Scene::NONE) {
                throw_ball(world, wish, ball == Scene::HEAVY);
            }
            if (scene.met.exchange(false)) {
                world.meet();
            }
            if (scene.echo_lands.exchange(false) && world.cut < 0) {
                world.thump(scene.echo_at, -7.0F);
            }
            world.step(1.0F / life.steps, { wish, scene.echo_at, scene.echo_weight });
        }
        if (++count % 24 == 0) {
            scene.now.set(world);
        }
    };
}

/**
 * @brief Looks ahead on a thread of its own.
 *
 * As long as nothing is coming it only watches. When the ball is about to reach you it stops the
 * present, and runs four copies of it on, one for each thing you could do.
 */
inline Vruta::FreeRoutine ahead(Vruta::WorkerId worker, Scene& scene)
{
    auto& self = co_await OnWorker { worker };
    bool seen = false; // this ball has been looked at
    while (!self.should_terminate) {
        co_await SteadyDelay { 0.015 };
        const World now = scene.now.get();
        seen = seen && now.ball.here;
        if (seen || !now.ball.here || scene.still || now.person.down > 0.0F) {
            continue;
        }
        const bool heavy = now.ball.heavy > 1.0F;
        const Outside as_it_is { { scene.wish(now).along }, scene.echo_at, scene.echo_weight };
        const Outcome likely = scene.futures[0]->run(now, as_it_is, heavy ? 2.0F : 1.2F);
        const bool comes_down = now.ball.at.y < room.top + 3.6F && now.ball.goes.y < 0.0F;
        if (heavy ? !likely.fell || !comes_down : !likely.hit || *likely.hit > life.before) {
            continue;
        }

        seen = true;
        scene.still = true;
        co_await SteadyDelay { 0.02 };
        const World stopped = scene.now.get();
        const std::array wishes { as_it_is.wish, Wish { -4.2F }, Wish { 4.2F },
            Wish { 0.0F, true } };
        std::vector<Outcome> outcomes;
        for (size_t i = 0; i < wishes.size(); ++i) {
            const Outside then { wishes[i], scene.echo_at, scene.echo_weight };
            outcomes.push_back(scene.futures[i]->run(stopped, then, heavy ? 2.2F : 1.7F));
        }
        scene.outcomes.publish(std::move(outcomes));
        ++scene.looks;
    }
}

/** The one you were: moments of you that were kept, on the string as it is. */
struct Echo {
    using Kept = Kakshya::FrameRing<World>;

    std::shared_ptr<Kept> kept = Kept::create(400);
    World then;
    glm::vec2 stands {};
    float solid {}, leapt {};
    float worn {}; ///< how few moments are kept, just after one of them was used
    int pictures {};
    bool wanted {};

    void follow(Scene& scene, const World& now, float passed)
    {
        worn = std::max(worn - 0.1F * passed, 0.0F);
        const int between = 1.0F + 14.0F * worn;
        if (!scene.still && now.cut < 0 && ++pictures % between == 0) {
            kept->append(std::make_shared<const World>(now), now.time);
        }
        const auto moment = kept->sample(now.time - life.ago);
        solid = Kinesis::damp(solid, wanted && moment ? 1.0F : 0.0F, 0.4F, passed);
        if (moment) {
            then = *moment;
        }

        const auto& you = then.person;
        const float above = you.at.y - then.height(you.at.x);
        const bool broken = now.cut >= 0; // then it still has the string it was on
        stands = { you.at.x, broken ? you.at.y : now.height(you.at.x) + above };

        const bool touches = moment && solid > 0.5F && !broken && above < 0.06F;
        scene.echo_at = you.at.x;
        scene.echo_weight = touches ? 0.8F * string.person : 0.0F;
        scene.echo_lands = scene.echo_lands || (touches && leapt > 0.25F);
        leapt = above < 0.06F ? 0.0F : std::max(leapt, above);
    }

    /** The moment that goes on as you. */
    [[nodiscard]] World goes_on(double time) const
    {
        World again = then;
        again.time = time;
        again.ball = {};
        return again;
    }

    /** A moment that was used is spent, so memory begins again, and badly. */
    void spend()
    {
        kept = Kept::create(400);
        solid = 0.0F;
        worn = 1.0F;
    }
};
