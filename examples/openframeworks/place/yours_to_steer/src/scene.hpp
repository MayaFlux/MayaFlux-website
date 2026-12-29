#pragma once

#include "world.hpp"

constexpr struct {
    int steps = 4800; ///< a second, when all is well
    std::array<int, 5> coarser { 1, 2, 4, 8, 12 }; ///< the last is more than the string can take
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

/** The keys that are down, and who they move. */
struct Steering {
    std::atomic<bool> left { false }, right { false }, waits { false }, leaps { false };
    std::atomic<bool> runs { false };
    std::atomic<bool> visitor { false }; ///< it is the visitor you are, and not the figure
    std::atomic<float> fresh { 0.0F }; ///< seconds until the one you moved decides again

    /** What the keys ask of somebody, if anything. */
    [[nodiscard]] std::optional<Wish> of(bool the_visitor) const
    {
        if (visitor != the_visitor || fresh <= 0.0F) {
            return std::nullopt;
        }
        const int way = right - left;
        return Wish { .along = (runs ? 4.2F : 2.2F) * way, .chosen = true, .leaps = leaps };
    }

    void pass(float seconds)
    {
        const bool any = left || right || waits || leaps;
        fresh = any ? 0.8F : std::max(fresh - seconds, 0.0F);
    }
};

/** What the clocks have in common: whoever knows something new leaves it here. */
struct Scene {
    using Kept = Kakshya::FrameRing<World>;

    Shown<World> now, spare;
    std::shared_ptr<Kept> kept = Kept::create(720);
    World then; ///< the past that is shown, on the clock of the picture

    std::vector<std::unique_ptr<Future>> futures;
    Memory::SnapshotCell<Foresight> sight;
    std::atomic<float> foresight { 1.0F }; ///< from worn out to keen
    std::atomic<Wish> wish { Wish {} }; ///< what the figure has made up its mind to do
    Steering steering;

    std::atomic<int> coarse { 0 }; ///< which of life.coarser the string is stepped at
    std::atomic<bool> broken { false }, take_over { false };
    std::atomic<int> replaced { 0 };

    std::atomic<glm::vec2> hand { glm::vec2(0.0F) };
    std::atomic<bool> held { false }, met { false };
    std::atomic<glm::vec2> stamp { glm::vec2(0.0F) }; ///< how hard the visitor steps, and where

    /** What the figure does: what a hand asks, or what it wants itself. */
    [[nodiscard]] Wish wants() const { return steering.of(false).value_or(wish.load()); }
};

/** The present: stepped on the clock of the sound. */
inline auto live(Scene& scene)
{
    return [&scene, world = World {}, count = 0]() mutable {
        if (scene.take_over.exchange(false)) {
            world = scene.spare.get();
        }
        if (scene.met.exchange(false) && !scene.held) {
            world.meet();
        }
        const float every = life.coarser[scene.coarse];
        if (std::fmod(++count, every) == 0.0F) {
            const glm::vec2 stamp = scene.stamp;
            world.step(
                every / life.steps, { scene.hand, scene.held, scene.wants(), stamp.x, stamp.y });
        }
        if (count % 24 == 0) {
            scene.broken = !world.whole();
            scene.now.set(world);
        }
    };
}

/** What may come: copies of the present, run ahead on a thread of their own. */
inline Vruta::FreeRoutine ahead(Vruta::WorkerId worker, Scene& scene)
{
    auto& self = co_await OnWorker { worker };
    size_t before = 0;
    while (!self.should_terminate) {
        co_await SteadyDelay { 0.1 };
        const float keen = scene.foresight;
        const World now = scene.now.get();
        const auto old = scene.kept->sample(now.time - 1.2 * (1.0 - keen));
        const World& from = keen < 0.99F && old ? *old : now;
        if (!from.whole()) {
            continue;
        }
        const size_t tries = 1.0F + 4.0F * keen;
        const float seconds = glm::mix(0.3F, 2.0F, keen);
        auto sight = look_ahead(
            std::span(scene.futures).first(tries), from, seconds, before, scene.steering.of(false));
        before = sight.chosen;
        scene.wish = sight.futures[before].wish;
        scene.sight.publish(std::move(sight));
    }
}

/** The last good moment is brought up to now, and takes the place of the one that broke. */
inline void take_over(Scene& scene)
{
    const double time = scene.now.get().time;
    if (const auto good = scene.kept->sample(time - 0.8)) {
        scene.spare.set(catch_up(*good, time));
        ++scene.replaced;
        scene.coarse = 0;
        scene.take_over = true;
    }
}

/** Somebody who lives on the string as it was, and whose steps are felt on the string as it is. */
struct Visitor {
    glm::vec2 at { 5.0F, room.top };
    float way { 1.0F }, rise {}, fright {}, walked {};
    float stamps {}; ///< how hard a foot has just come down

    void startle()
    {
        if (fright <= 0.0F) {
            fright = 0.7F;
            rise = 3.6F;
        }
    }

    void walk_on(const World& then, float passed, const std::optional<Wish>& steered)
    {
        fright = std::max(fright - passed, 0.0F);
        float along = 1.3F * way;
        if (steered && fright <= 0.0F) {
            along = steered->along;
            way = along == 0.0F ? way : Kinesis::sign_nonzero(along);
            if (steered->leaps && at.y < then.height(at.x) + 0.06F) {
                rise = 6.0F;
            }
        }
        const float before = std::floor(2.0F * walked);
        at.x += passed * along;
        walked += passed * std::abs(along);
        if (at.x < 1.0F || at.x > room.wide - 1.0F) {
            way = at.x < 1.0F ? 1.0F : -1.0F;
            at.x = glm::clamp(at.x, 1.0F, room.wide - 1.0F);
        }

        rise -= passed * bouncing.falls;
        at.y += passed * rise;
        const float under = then.height(at.x);
        const bool fell = at.y < under && rise < -1.5F;
        if (at.y < under + 0.05F) {
            at.y = under;
            rise = 0.0F;
        }
        const bool steps = at.y == under && std::floor(2.0F * walked) != before;
        stamps = fell ? 90.0F : steps ? 30.0F : 0.0F;
    }
};
