#pragma once

#include "calls.hpp"

#include "MayaFlux/Buffers/Staging/DataWriteProcessor.hpp"

/** @brief How the cloths hang. The shader has the first two as well. */
constexpr struct {
    int kept { 512 }; ///< moments of each voice, which it is woven of
    int people { room.count };
    float step { 1.0F / 60.0F }; ///< seconds
    float stiff { 70.0F }; ///< how fast a cloth goes back
    float calm { 3.4F }; ///< how soon it hangs still
    float sags { 0.34F }; ///< while somebody waits
} cloth;

/** @brief What the hand is doing. */
struct Hand {
    int from { -1 }; ///< the person it pulls a thread out of
    int holds { -1 }; ///< the call it has taken hold of
    glm::vec2 at {}, began {};
};

/**
 * @brief Five cloths, hung where the five are heard.
 *
 * Each is woven of what its own voice did. A call pulls on both, waiting makes one sag, and when a
 * call is cut nothing holds them any more and they swing back. The card is told how each hangs
 * and what was just said. It does the weaving.
 */
struct Picture {
    using Moment = std::array<glm::vec4, cloth.people>;

    /** @brief What the card is told of a cloth. */
    struct Hangs {
        glm::vec4 place; ///< where, how large, how it is turned
        glm::vec4 pulled; ///< to where, how far it sags, how much it shakes
    };
    /** @brief And of a thread. */
    struct Thread {
        glm::vec4 people { -1.0F }; ///< who, whom, how tight, how loud
        glm::vec4 through {}; ///< where the hand has it, and how much
    };

    std::shared_ptr<Buffers::VKBuffer> moments;
    std::shared_ptr<Buffers::DataWriteProcessor> writer;
    Moment now {};
    std::array<Hangs, cloth.people> hangs {};
    std::array<glm::vec3, cloth.people> goes {}; ///< how fast each is pulled, and sinks
    std::array<Thread, manners.calls + 1> threads; ///< the last is the one in the hand
    int newest {};
    float seconds {};

    explicit Picture(const std::shared_ptr<Core::Window>& window)
    {
        for (int who = 0; who < cloth.people; ++who) {
            const auto& person = room.all[who];
            hangs[who].place = { person.home, person.size, 0.3F * std::sin(2.3F * who + 0.6F) };
        }
        const size_t whole = cloth.kept * sizeof(Moment);
        moments = vega.VKBuffer(whole, Buffers::VKBuffer::Usage::HOST_STORAGE,
                      Kakshya::DataModality::UNKNOWN)
            | Graphics;
        writer = create_processor<Buffers::DataWriteProcessor>(moments);
        writer->write_buffer(moments, std::vector<uint8_t>(whole));

        auto wall = vega.mint(StructureConfig::Object {
            .mesh = Kinesis::generate_box(glm::vec3(0.0F), glm::vec3(4.0F, 2.5F, 0.01F)),
            .render = { .target_window = window, .fragment_shader = "cloths.frag" },
        });
        auto drawn = wall->get_render_processor();
        drawn->set_view_transform(Kinesis::look_at_perspective({ 0.0F, 0.0F, 2.0F },
            glm::vec3(0.0F), glm::radians(45.0F), aspect_ratio(window), 0.1F, 10.0F));
        drawn->add_binding("moments", { 1, 0 });
        drawn->add_binding("told", { 1, 1 });
        drawn->bind_buffer("moments", moments);
        drawn->feed("told", [this] {
            std::vector<glm::vec4> told { glm::vec4(newest, seconds, 0.0F, 0.0F) };
            for (const auto& [place, pulled] : hangs) {
                told.insert(told.end(), { place, pulled });
            }
            for (const auto& [people, through] : threads) {
                told.insert(told.end(), { people, through });
            }
            return Kakshya::DataVariant(std::move(told));
        });
    }

    void show(const Board& on, const Hand& hand)
    {
        seconds += cloth.step;
        weave(on);
        std::array<glm::vec3, cloth.people> wants {};
        for (int which = 0; which < manners.calls; ++which) {
            pull(on, hand, which, wants);
        }
        auto& loose = threads.back();
        loose.people.x = hand.from;
        loose.through = { hand.at, 1.0F, 0.0F };
        if (hand.from >= 0) {
            const auto to = hand.at - room.all[hand.from].home;
            wants[hand.from] += glm::vec3(0.35F * to, 0.0F);
        }
        for (int who = 0; who < cloth.people; ++who) {
            swing(who, wants[who]);
        }
    }

private:
    void weave(const Board& on)
    {
        newest = (newest + 1) % cloth.kept;
        for (int who = 0; who < cloth.people; ++who) {
            const auto& heard = on.people.seen[who];
            const float usual = 230.0F * room.all[who].speed;
            const float bend = std::log2(std::max(heard.pitch.load(), 60.0F) / usual);
            auto& own = now[who];
            own.x = Kinesis::damp(own.x, std::min(9.0F * heard.loud, 1.2F), 0.039F, cloth.step);
            own.y = Kinesis::damp(own.y, heard.hiss.load(), 0.033F, cloth.step);
            own.z = Kinesis::damp(own.z, std::tanh(bend), 0.2F, cloth.step);
        }
        // The writer makes a byte of every number, so it is given the bytes themselves.
        std::vector<uint8_t> bytes(sizeof(Moment));
        std::memcpy(bytes.data(), now.data(), bytes.size());
        writer->write_buffer(moments, bytes, newest * bytes.size());
    }

    /** @brief What a call does to the two in it. */
    void pull(const Board& on, const Hand& hand, int which, std::span<glm::vec3> wants)
    {
        const auto& call = on.calls[which];
        auto& [people, through] = threads[which];
        if (!call.taken) {
            people.x = -1.0F;
            return;
        }
        const int from = call.from, to = call.to;
        const auto across = room.all[to].home - room.all[from].home;
        const float far = glm::length(across);
        const auto way = across / far;
        const float loud = std::max(now[from].x, now[to].x);
        const bool held = hand.holds == which;
        const float tight = people.x < 0.0F ? 0.0F : people.z;
        const float wants_to_be = call.talking ? 1.0F : 0.25F;
        people = { from, to, Kinesis::damp(tight, wants_to_be, 0.2F, cloth.step), loud };
        through = held ? glm::vec4(hand.at, 1.0F, 0.0F) : glm::vec4(0.0F);

        if (call.talking) { // they meet between them, and whoever speaks pulls harder
            const float gap = far - 0.75F * (room.all[from].size + room.all[to].size);
            const float share = 0.5F + 0.22F * (now[from].x - now[to].x);
            wants[from] += glm::vec3(way * std::max(gap, 0.12F) * (1.0F - share), 0.0F);
            wants[to] -= glm::vec3(way * std::max(gap, 0.12F) * share, 0.0F);
        } else {
            const float waits = 0.25F * call.rings + 0.35F * call.tries;
            const float most = std::min(cloth.sags, 0.85F * room.all[from].size);
            wants[from] += glm::vec3(0.16F * way, most * std::min(waits, 1.6F));
            wants[to] -= glm::vec3(0.10F * now[from].x * way, 0.0F);
        }
        if (held) {
            const auto off = hand.at - hand.began;
            wants[from] += glm::vec3(0.4F * off, 0.0F);
            wants[to] += glm::vec3(0.4F * off, 0.0F);
        }
    }

    void swing(int who, const glm::vec3& wants)
    {
        auto& pulled = hangs[who].pulled;
        auto& fast = goes[who];
        glm::vec3 is { pulled };
        fast += cloth.step * (cloth.stiff * (wants - is) - cloth.calm * fast);
        is += cloth.step * fast;
        const float shakes = std::min(glm::length(fast) * 0.35F, 1.0F);
        pulled = { is, std::max(shakes, pulled.w * 0.965F) };
    }
};
