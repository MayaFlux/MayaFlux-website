#pragma once

#include "ground.hpp"

constexpr struct {
    int steps = 4800; ///< a second, when all is well
    std::array<int, 5> coarser { 1, 2, 4, 8, 12 }; ///< the last is more than the string can take
    float picture = 1.0F / 60.0F; ///< seconds from one picture to the next
} life;

/** The newest value of something that is read at many places. */
template <typename T> struct Shown {
    void set(const T& next)
    {
        const Memory::SerializedSeqlockWriteGuard guard(lock); // a hand and a worker may both write
        value = next;
    }

    [[nodiscard]] T get() const
    {
        T copy = value;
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

/** The tenth of a second that a time is in. */
inline int64_t tenth(double time) { return 10.0 * time; }

/** Which tenths of a second have been rubbed out of the past. Asked and told from any thread. */
struct Gaps {
    std::array<std::atomic<int64_t>, 128> gone {}; ///< the last twelve seconds or so

    void rub_out(double time)
    {
        if (const int64_t at = tenth(time); at > 0) {
            gone[at % gone.size()] = at;
        }
    }

    [[nodiscard]] bool has(double time) const
    {
        const int64_t at = std::max<int64_t>(tenth(time), 1);
        return gone[at % gone.size()] == at;
    }
};

/** What the clocks have in common: whoever knows something new leaves it here. */
struct Scene {
    using Kept = Kakshya::FrameRing<World>;

    Shown<World> now, spare;
    Shown<World> broke; ///< what was replaced last
    std::shared_ptr<Kept> kept = Kept::create(720);
    Gaps gaps;
    World then; ///< the past that is shown, on the clock of the picture
    bool past {}; ///< whether there is one, just there
    std::atomic<double> shown { 0.0 }; ///< the time that then shows

    std::vector<std::unique_ptr<Future>> futures;
    Memory::SnapshotCell<Foresight> sight;
    std::atomic<float> foresight { 1.0F }; ///< from worn out to keen
    std::array<std::atomic<float>, 5> reach { 2.0F, 2.0F, 2.0F, 2.0F, 2.0F }; ///< seconds of each
    std::array<std::atomic<glm::vec2>, 5> holes {}; ///< where a trail was rubbed out
    std::atomic<Wish> wish { Wish {} }; ///< what the figure has made up its mind to do
    Steering steering;

    std::atomic<int> coarse { 0 }; ///< which of life.coarser the string is stepped at
    std::atomic<bool> broken { false }, take_over { false };
    std::atomic<int> replaced { 0 };

    std::atomic<glm::vec2> hand { glm::vec2(0.0F) };
    enum Holds : uint8_t { NOTHING, FIGURE, VISITOR, STRING };
    std::atomic<Holds> holds { NOTHING }; ///< what else the hand has, on its way to another time
    std::atomic<glm::vec2> visitor_at { glm::vec2(0.0F) };
    std::atomic<bool> trade { false }; ///< the two people are to trade times
    std::atomic<int> swapped { 0 };

    std::array<Shown<Stones>, 2> stones {
        Shown<Stones> { .value = Stones({ glm::vec3(0.7F, -0.25F, 0.95F), { 1.65F, -0.35F, 1.1F },
                            { 2.45F, -0.2F, 0.7F } }) },
        Shown<Stones> { .value = Stones({ glm::vec3(0.6F, -0.2F, 0.75F), { 1.45F, -0.45F, 1.2F },
                            { 2.4F, -0.2F, 0.85F } }) }
    };
    std::array<Painter, 2> painters { Painter(11), Painter(12) };
    std::array<Shown<Ground>, 2> ground; ///< what there is to stand on
    Colony cells;

    /** Everything that has happened. The cells grow when this changes. */
    [[nodiscard]] int happened() const { return now.get().landings + replaced + swapped; }
    std::atomic<bool> held { false }, met { false };
    std::atomic<glm::vec2> rub { glm::vec2(0.0F) }; ///< how hard the string is rubbed, and where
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
        if (count % 480 == 0) {
            world.stones = { scene.ground[0].get(), scene.ground[1].get() };
        }
        const float every = life.coarser[scene.coarse];
        if (std::fmod(++count, every) == 0.0F) {
            const glm::vec2 stamp = scene.stamp, rub = scene.rub;
            world.step(every / life.steps,
                { scene.hand, scene.held, scene.wants(), stamp.x, stamp.y, rub.x, rub.y });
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
        std::array<float, 5> reach {};
        for (size_t i = 0; i < reach.size(); ++i) {
            reach[i] = std::min(glm::mix(0.3F, 2.0F, keen), scene.reach[i].load());
        }
        auto sight = look_ahead(std::span(scene.futures).first(tries), from, reach, before,
            scene.rub, scene.steering.of(false));
        before = sight.chosen;
        scene.wish = sight.futures[before].wish;
        scene.sight.publish(std::move(sight));
    }
}

/** Paints a cliff on a thread of its own. Nobody waits for it. */
inline Vruta::FreeRoutine paint(Vruta::WorkerId worker, Scene& scene, int which)
{
    auto& self = co_await OnWorker { worker };
    while (!self.should_terminate) {
        Painter& painter = scene.painters[which];
        painter.go_over(scene.stones[which].get());
        scene.ground[which].set(painter.shows.read()->ground);
        co_await SteadyDelay { 0.002 };
    }
}

/** Puts another world into the place of the present. What was the present is left behind. */
inline void put(Scene& scene, const World& next)
{
    scene.broke.set(scene.now.get());
    scene.spare.set(next);
    scene.rub = glm::vec2(0.0F);
    scene.take_over = true;
}

/** The moment that then shows is now again. */
inline void go_back(Scene& scene)
{
    const double shown = scene.shown;
    const auto good = scene.gaps.has(shown) ? nullptr : scene.kept->sample(shown);
    if (good && good->whole()) {
        World again = *good;
        again.time = scene.now.get().time;
        put(scene, again);
        ++scene.swapped;
    }
}

/** What was only going to happen has happened, up to a place on its trail. */
inline void go_ahead(Scene& scene, const Foresight& sight, size_t which, double until)
{
    World then = sight.from;
    while (then.time < until) {
        then.step(1.0F / 1200.0F, { .wish = sight.futures[which].wish });
    }
    if (then.whole()) {
        put(scene, then);
        ++scene.swapped;
    }
}

/**
 * @brief Puts a string that holds into the place of the one that broke.
 *
 * It looks back through what was kept for the newest moment with a string that was not yet worn.
 * Moments that have been rubbed out cannot help. With none left the string is a new one, and flat.
 */
inline void take_over(Scene& scene)
{
    World next = scene.now.get();
    World good;
    for (double ago = 0.6; ago < 11.0; ago += 0.1) {
        const auto kept
            = scene.gaps.has(next.time - ago) ? nullptr : scene.kept->sample(next.time - ago);
        if (kept && kept->whole() && std::ranges::max(kept->worn) < 0.35F) {
            good = catch_up(*kept, next.time);
            break;
        }
    }
    next.up = good.up;
    next.speed = good.speed;
    next.worn = good.worn;
    next.cut = -1;
    scene.coarse = 0;
    put(scene, next);
    ++scene.replaced;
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

    /** Walks on the past. Where there is none, there is nothing to stand on. */
    void walk_on(const World* past, float passed, const std::optional<Wish>& steered)
    {
        fright = std::max(fright - passed, 0.0F);
        if (!past) {
            fright = 0.5F;
            rise -= passed * bouncing.falls;
            at.y = std::max(at.y + passed * rise, -2.5F);
            stamps = 0.0F;
            return;
        }
        const World& then = *past;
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
