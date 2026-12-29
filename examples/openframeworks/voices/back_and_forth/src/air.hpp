#pragma once

#include "throat.hpp"

using Nodes::Network::CombineOperator;
using Nodes::Network::DeriveOperator;
using Nodes::Network::RelationNetwork;
using Nodes::Network::RelationSlot;
using Nodes::Network::StepOperator;

/** @brief What a room does to a voice. Times are in seconds. */
struct Acoustics {
    double walks { 0.05 }; ///< to get to another place
    double leaves { 0.05 }; ///< to get further away
    double quietens { 0.06 };
    double width { 0.46 }; ///< how far to the side a voice can be
    double far { 0.6 }; ///< how much is lost at the end of the room
    double dull { 0.14 }; ///< how much of the high still arrives from there
    double loud { 0.8 };
};

/** @brief How much of a sound is hiss, from 0 to 1. */
inline double hiss_of(std::span<const double> sound)
{
    double whole = 0.0, rough = 0.0;
    for (size_t i = 1; i < sound.size(); ++i) {
        whole += sound[i] * sound[i];
        rough += (sound[i] - sound[i - 1]) * (sound[i] - sound[i - 1]);
    }
    return std::min(rough / (whole + 1e-6), 1.0);
}

/**
 * @brief The air between some people and two ears.
 *
 * Each of them has five slots in a network. One is their voice. Three follow where they are and how
 * much they hold back, and the last is the voice as it arrives from there. The two outputs are the
 * ears, and each is made of all the slots.
 */
struct Air {
    enum Part : uint8_t { VOICE, SIDE, AWAY, SOFT, ARRIVES, PARTS };

    /** @brief Where somebody is. They walk there, and are heard on the way. */
    struct Place {
        std::atomic<double> side {}, far {}; ///< -1 left, 1 right, and 1 is the end of the room
        std::atomic<double> soft { 1.0 };
    };

    std::span<Throat> people;
    Acoustics room;
    std::vector<Place> places;
    std::vector<std::atomic<float>> loud;
    std::function<void(int who, std::span<const double> voice)> hears; ///< every voice by itself
    std::function<void(uint32_t frames)> moves; ///< before every block, for whoever is on their way
    std::shared_ptr<RelationNetwork> network = vega.RelationNetwork();

    Air(std::span<Throat> all, const Acoustics& like)
        : people(all)
        , room(like)
        , places(all.size())
        , loud(all.size())
    {
        for (size_t slot = 0; slot < PARTS * people.size(); ++slot) {
            network->add_slot({ .level = slot % PARTS == SOFT ? 1.0 : 0.0 });
        }
        network->add<StepOperator>(
            [this](const auto&, std::span<RelationSlot> slots, uint32_t frames) {
                if (moves) {
                    moves(frames);
                }
                speak(slots, frames);
            });
        for (size_t who = 0; who < people.size(); ++who) {
            auto& place = places[who];
            const size_t first = PARTS * who;
            follow(first + SIDE, room.walks, [&place] {
                return std::clamp(place.side.load(), -1.0, 1.0);
            });
            follow(first + AWAY, room.leaves, [&place] { return place.far.load(); });
            follow(first + SOFT, room.quietens, [&place] { return place.soft.load(); });
            // The high does not get as far as the low.
            const std::vector<size_t> from { first + VOICE, first + AWAY, first + ARRIVES };
            network->add<DeriveOperator>(
                first + ARRIVES, from, [most = room.dull](std::span<const double> now) {
                    return now[2] + (now[0] - now[2]) * std::lerp(0.95, most, now[1]);
                });
        }
        auto ears = network->add<CombineOperator>(network->slot_count(), 2);
        ears->output(0).combine([this](auto slots) { return heard(slots, -1.0); });
        ears->output(1).combine([this](auto slots) { return heard(slots, 1.0); });
    }
    Air(const Air&) = delete;
    Air& operator=(const Air&) = delete;

    /** @brief The network is the left ear, and its second output is the right one. */
    void open()
    {
        network | Audio[0];
        attach_quick_process([this](const std::shared_ptr<Buffers::AudioBuffer>& ear) {
            if (const auto right = network->get_output_block(1)) {
                std::ranges::copy(*right, ear->get_data().begin());
            }
        },
            vega.AudioBuffer() | Audio[1]);
    }

    void takes(const Words& words)
    {
        for (auto& throat : people) {
            throat = {};
            throat.voice = words.voice;
            throat.rate = words.rate;
        }
    }

    void goes(int who, double side, double far)
    {
        places[who].side = side;
        places[who].far = far;
    }

    /** @brief They are where they were sent already, without the way there. */
    void arrives(int who)
    {
        network->get_slot(PARTS * who + SIDE).level = places[who].side;
        network->get_slot(PARTS * who + AWAY).level = places[who].far;
    }

private:
    void speak(std::span<RelationSlot> slots, uint32_t frames)
    {
        for (size_t who = 0; who < people.size(); ++who) {
            const auto voice = slots[PARTS * who + VOICE].prepare_block(frames);
            std::ranges::generate(voice, [this, who] { return people[who].sample(); });
            loud[who] = Discrete::rms(voice, 1, frames, frames).front();
            if (hears) {
                hears(who, voice);
            }
        }
    }

    /** @brief A slot that is always on its way to what is asked of it. */
    void follow(size_t slot, double seconds, Nodes::Network::Source goal)
    {
        const double step = 1.0 / Config::get_sample_rate();
        auto rule = network->add<DeriveOperator>(slot, std::vector { slot },
            [seconds, step](std::span<const double> now, std::span<double> to) {
                return Kinesis::damp(now[0], to[0], seconds, step);
            },
            std::vector { 0.0 });
        rule->map("c0", std::move(goal));
    }

    [[nodiscard]] double heard(std::span<const double> slots, double ear) const
    {
        double sum = 0.0;
        for (; !slots.empty(); slots = slots.subspan(PARTS)) {
            const double nears = 1.0 - room.far * slots[AWAY];
            const double share = std::sqrt(0.5 + ear * room.width * slots[SIDE]);
            sum += room.loud * nears * slots[SOFT] * share * slots[ARRIVES];
        }
        return Kinesis::soft_limit(sum, 0.6, 0.9);
    }
};
