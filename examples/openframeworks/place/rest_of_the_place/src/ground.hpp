#pragma once

#include "world.hpp"

/** Three stones on a cliff. They sink under a foot, give way to the ball, and come slowly back. */
struct Stones {
    std::array<glm::vec3, 3> are; ///< where each is on its cliff, and how big
    std::array<glm::vec3, 3> rest;
    std::array<glm::vec2, 3> go {};

    explicit Stones(const std::array<glm::vec3, 3>& where)
        : are(where)
        , rest(where)
    {
    }

    /** Something is on them or has hit them: it pushes, the more the nearer it is. */
    void push(const glm::vec2& at, const glm::vec2& how)
    {
        for (size_t i = 0; i < are.size(); ++i) {
            const float off = std::abs(at.x - are[i].x) / are[i].z;
            const bool touches = at.y < are[i].y + are[i].z + 0.5F;
            go[i] += touches ? std::max(1.0F - off, 0.0F) * how : glm::vec2(0.0F);
        }
    }

    void pass(float seconds)
    {
        for (size_t i = 0; i < are.size(); ++i) {
            const glm::vec2 home = glm::vec2(rest[i]) - glm::vec2(are[i]);
            go[i] += seconds * (5.0F * home - 2.2F * go[i]);
            are[i] += glm::vec3(seconds * go[i], 0.0F);
        }
    }
};

/** The painting on a cliff. A rough one takes no time, a clear one as long as it takes. */
constexpr struct {
    int points = 80; ///< to a unit
    int wide = cliff.wide * points, high = 2 * points;
    int rays = 8; ///< for each point, each time over
    int clear = 500; ///< times over, until it is good enough to stop
    int moving = 5; ///< how many of them count while a stone is on the move
    glm::vec3 lamp { -0.45F, 0.68F, 0.58F };
    std::array<glm::vec3, 3> paints { glm::vec3(0.42F, 0.21F, 0.17F),
        glm::vec3(0.17F, 0.19F, 0.29F), glm::vec3(0.38F, 0.28F, 0.22F) };
} easel;

/** A picture that is still being painted, and what can be stood on in it. */
struct Canvas {
    std::vector<uint8_t> pixels = std::vector<uint8_t>(4 * easel.wide * easel.high, 0);
    Ground ground; ///< how high the paint is, in each column
};

/**
 * @brief Paints what stands on a cliff, by following light, over and over.
 *
 * Each time over adds a little light to what is there, so the picture is rough at first and clears
 * for as long as nothing moves. What is on the canvas is there, and can be stood on.
 */
class Painter {
public:
    Memory::SnapshotCell<Canvas> shows;
    std::atomic<bool> rubbed { false }; ///< the paint is to come off

    explicit Painter(uint32_t seed)
        : chance(Kinesis::Stochastic::Algorithm::UNIFORM, seed)
    {
    }

    /** Goes over the whole picture once, unless it is clear and nothing has moved. */
    void go_over(const Stones& stones)
    {
        float moved = 0.0F;
        for (size_t i = 0; i < seen.size(); ++i) {
            moved = std::max(moved, glm::distance(seen[i], stones.are[i]));
        }
        if (rubbed.exchange(false)) {
            dry = 0.0F;
        }
        if (moved > 0.002F) {
            seen = stones.are;
            times = std::min(times, easel.moving);
        }
        if (times >= easel.clear && dry >= 1.0F) {
            return;
        }
        times = std::min(times + 1, easel.clear);
        dry = std::min(dry + 0.012F, 1.0F);
        for (int i = 0; i < easel.wide * easel.high; ++i) {
            const glm::vec4 light = look(i % easel.wide, i / easel.wide);
            picture[i] = glm::mix(picture[i], light, 1.0F / times);
            put(i, picture[i]);
        }
        measure();
        shows.publish(canvas);
    }

private:
    /** A little of the light that comes from one point, and how much of the point is stone. */
    glm::vec4 look(int x, int y)
    {
        glm::vec4 sum(0.0F);
        for (int n = 0; n < easel.rays; ++n) {
            const glm::vec2 at(
                (x + chance.unit()) / easel.points, (y + chance.unit()) / easel.points);
            const bool on = std::ranges::any_of(
                seen, [&](const glm::vec3& s) { return glm::distance(at, glm::vec2(s)) < s.z; });
            if (on) {
                sum += glm::vec4(follow({ at, 4.0F }, { 0.0F, 0.0F, -1.0F }), 1.0F);
            }
        }
        return sum / glm::vec4(easel.rays);
    }

    /** Where light that reaches the eye has come from. */
    glm::vec3 follow(glm::vec3 from, glm::vec3 way)
    {
        glm::vec3 through(1.0F);
        for (int bounce = 0; bounce < 4; ++bounce) {
            float far = way.y < 0.0F ? -from.y / way.y : 1.0e9F; // the top of the cliff
            glm::vec3 out(0.0F, 1.0F, 0.0F), paint(0.16F, 0.12F, 0.14F);
            for (size_t i = 0; i < seen.size(); ++i) {
                const glm::vec3 off = from - glm::vec3(glm::vec2(seen[i]), 0.0F);
                const float b = glm::dot(off, way), size = seen[i].z;
                const float d = b * b - glm::dot(off, off) + size * size;
                const float t = d > 0.0F ? -b - std::sqrt(d) : -1.0F;
                if (t > 1.0e-3F && t < far) {
                    far = t;
                    out = (off + t * way) / size;
                    paint = easel.paints[i];
                }
            }
            if (far > 1.0e8F) {
                const float bright = glm::smoothstep(0.75F, 0.92F, glm::dot(way, easel.lamp));
                const glm::vec3 dusk(0.09F, 0.10F, 0.20F), warm(4.4F, 3.0F, 2.0F);
                return through * (dusk + bright * warm);
            }
            from += far * way;
            through *= paint;
            const glm::vec3 any(chance(-1.0, 1.0), chance(-1.0, 1.0), chance(-1.0, 1.0));
            way = glm::normalize(1.01F * out + glm::normalize(any + glm::vec3(1.0e-4F)));
        }
        return glm::vec3(0.0F);
    }

    void put(int i, const glm::vec4& light)
    {
        const glm::vec3 c = glm::vec3(light) / std::max(light.a, 0.01F);
        const glm::vec3 shown = glm::pow(c / (c + 1.0F), glm::vec3(1.0F / 2.2F));
        const glm::vec4 paint = 255.0F * glm::vec4(shown, light.a * dry);
        uint8_t* to
            = &canvas.pixels[4 * ((easel.high - 1 - i / easel.wide) * easel.wide + i % easel.wide)];
        for (int part = 0; part < 4; ++part) {
            to[part] = paint[part];
        }
    }

    /** The highest paint in each column that is dry enough to stand on. */
    void measure()
    {
        for (int i = 0; i < cliff.columns; ++i) {
            const int x = std::min(i * easel.wide / (cliff.columns - 1), easel.wide - 1);
            int row = 0;
            while (row < easel.high && canvas.pixels[4 * (row * easel.wide + x) + 3] < 128) {
                ++row;
            }
            const float tall = easel.high - row;
            canvas.ground.up[i] = tall / easel.points;
        }
    }

    std::array<glm::vec3, 3> seen {}; ///< the stones as they were the last time over
    int times {};
    float dry {}; ///< how much of the paint has come back, from 0 to 1
    std::vector<glm::vec4> picture
        = std::vector<glm::vec4>(easel.wide * easel.high, glm::vec4(0.0F));
    Canvas canvas;
    Kinesis::Stochastic::Stochastic chance;
};

/** The bottom of the gap, where the cells are. */
constexpr struct {
    int wide = 125, high = 34;
    int across = 8; ///< points of the picture to a cell
    int worth = 4; ///< generations that one thing happening is worth
    float cell = (room.right - room.left) / wide;
} patch;

/**
 * @brief Cells that have no clock.
 *
 * They grow when something happens somewhere else: a landing, a string that gives way, a time put
 * in place of another. Left alone they stay as they are for good.
 */
class Colony {
public:
    using Ages = std::array<uint8_t, patch.wide * patch.high>;

    Memory::SnapshotCell<Ages> alive;
    Memory::PendingQueue<glm::vec2, 256> cuts; ///< where something has come down on them

    /** Something has happened. What fell on them in the meantime has cleared them there. */
    void grow()
    {
        for (int i = 0; i < patch.worth; ++i) {
            next_generation();
        }
        cuts.drain([this](const glm::vec2& at) {
            for (int i = 0; i < patch.wide * patch.high; ++i) {
                const glm::vec2 cell(i % patch.wide + 0.5F, i / patch.wide + 0.5F);
                if (glm::distance(glm::vec2(room.left, 0.0F) + patch.cell * cell, at) < 0.28F) {
                    now[i] = 0;
                }
            }
        });
        alive.publish(now);
    }

private:
    void next_generation()
    {
        Ages next = now;
        for (int i = 0; i < patch.wide * patch.high; ++i) {
            const int x = i % patch.wide, y = i / patch.wide;
            const auto lives = [&](int cx, int cy) {
                return cx >= 0 && cx < patch.wide && cy >= 0 && now[cy * patch.wide + cx] > 0;
            };
            const float tall = (y + 1.0F) / patch.high;
            const int beside
                = lives(x - 1, y) + lives(x + 1, y) + lives(x - 1, y - 1) + lives(x + 1, y - 1);
            const bool stands = y == 0 || lives(x, y - 1);
            const double luck = chance.unit();
            if (now[i] > 0) {
                const bool falls = (!stands && beside < 2) || luck < 0.01 + 0.06 * tall * tall;
                next[i] = falls ? 0 : std::min(now[i] + 1, 60);
            } else if (stands) {
                const double likely = y == 0 ? 0.10 : 0.20 + 0.10 * beside;
                next[i] = luck < likely * (1.0 - 0.8 * tall) ? 1 : 0;
            }
        }
        now = next;
    }

    Ages now {};
    Kinesis::Stochastic::Stochastic chance { Kinesis::Stochastic::Algorithm::UNIFORM, 3 };
};
