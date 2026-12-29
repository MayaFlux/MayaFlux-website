#pragma once

#include "readers.hpp"

/** @brief How the voices push the sheet, and how it is asked to behave. */
struct Table {
    Sheet sheet;
    Readers readers;
    const Words* words {};
    std::function<void(int who, int phrase, int many)> read;
    std::function<void(int who)> stop;
    std::atomic<float> home { 1.2F }, winds { 0.0F };

    /** @brief One moment: the voices push, the sheet moves, and the voices are where it is. */
    void moment()
    {
        sheet.home = Kinesis::damp(sheet.home, home.load(), 0.4F, linen.step);
        for (int who = 0; who < circle.count; ++who) {
            const auto& seen = readers.seen[who];
            const auto& place = readers.places[who];
            const float loud = std::min(8.0F * seen.loud, 1.2F);
            if (loud < 0.03F && winds < 0.01F) {
                continue;
            }
            // A vowel draws the sheet apart round it, and turns it the more the higher it is.
            const float high = std::log2(seen.pitch / (225.0F * circle.all[who].speed));
            const float round = (who % 2 == 0 ? 1.0F : -1.0F) * (0.5F + high);
            const float turns = 3.6F * loud * round + winds * (who % 2 == 0 ? 1.0F : -1.0F);
            const float hiss = 2.5F * loud * seen.hiss;
            const glm::vec2 kick { hiss * get_uniform_random(-1.0, 1.0),
                hiss * get_uniform_random(-1.0, 1.0) };
            const double x = place.x, y = place.y;
            sheet.push({ x, y }, 0.42F, [=](glm::vec2 way) {
                return 3.4F * loud * way + turns * glm::vec2(-way.y, way.x) + kick;
            });
        }
        sheet.move();
        readers.stand_on(sheet);
    }
};

/**
 * @brief Who reads what, and how willing the sheet is.
 *
 * What becomes of the reading is not written here. That is between the voices and the sheet.
 */
inline void write_score(Kriya::EventChain& score, Table& on)
{
    const auto read = [&on](int who, int phrase, int many) {
        return [&on, who, phrase, many] { on.read(who, phrase, many); };
    };
    const auto lies = [&on](float home) { return [&on, home] { on.home = home; }; };
    const auto quiet = [&on] {
        return std::ranges::none_of(on.readers.reads, [](auto& reads) { return reads.load(); });
    };

    // Somebody reads. The sheet hardly gives.
    score.then(lies(26.0F)).wait(1.0).then(read(2, 0, 2)).when(quiet, {});

    // Two read it again from other places, into the folds that are there by then.
    score.then(lies(1.6F)).wait(0.8).then(read(0, 1, 3)).wait(2.2).then(read(3, 1, 3));
    score.when(quiet, {}).wait(1.0);

    // All of them, one after the other, and it gives more and more.
    score.then([&on] { on.home = 0.45F; ++on.readers.moved; });
    for (const int who : { 1, 4, 2, 0, 3 }) {
        score.then(read(who, 4, 12)).wait(1.3);
    }
    score.wait(12.0).then([&on] { on.home = 0.15F; ++on.readers.moved; }).wait(8.0);

    // Nobody can go on. It is wound up, and then it lets go.
    score.then([&on] { on.readers.held = true; }).wait(2.0);
    score.then([&on] { on.winds = 5.0F; }).wait(7.0);
    score.then([&on] { on.winds = 0.0F; on.home = 14.0F; on.readers.held = false; });
    score.wait(4.5);
    for (const int who : { 3, 0, 4, 1, 2 }) { // and one by one they are told to stop
        score.then([&on, who] { on.stop(who); }).wait(0.45);
    }
    score.wait(3.0);

    // What was said last, from the far end, and once more where it began.
    score.then(lies(1.2F)).then([&on] { ++on.readers.moved; }).then(read(1, 13, 1)).when(quiet, {});
    score.then(lies(20.0F)).wait(1.8).then(read(2, 17, 2)).when(quiet, {}).wait(5.0);
}
