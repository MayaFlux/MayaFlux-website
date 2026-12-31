#pragma once

#include "drums.hpp"
#include "pair.hpp"

/** @brief Everybody who is there. */
struct Courtyard {
    Pair ring { 740.0, 6.0, 0.5 };

    Pair clash { 1130.0, 3.4, 1.6 };

    Pair high { 1680.0, 7.3, 0.9 };

    Drums drums;
};

/** @brief Who comes, who waits for whom, and how it ends. Read it from top to bottom. */
void write(EventChain& score, Courtyard& on)
{
    score
        .then([&on] { on.ring.comes(); })

        .wait(11.0)

        .then([&on] { on.drums.starts(); })

        .wait(9.0)

        // Not after so many seconds, but when the line comes round.
        .when([&on] { return on.drums.at_the_top(); },
            [&on] {
                on.clash.strikes(1.8);
                on.drums.joined = true;
                on.ring.comes(0.4);
            })

        .wait(12.0)

        // The drums heat up, and over them the high ones come in and are struck.
        .parallel({
            [&on](EventChain& lane) {
                lane
                    .then([&on] {
                        on.drums.paced(Kinesis::TimeMaps::exponential(0.577, 0.34, 22.0));
                    })
                    .wait(24.0);
            },
            [&on](EventChain& lane) {
                lane
                    .then([&on] { on.high.comes(0.8); }, 5.0)
                    .then([&on] { on.clash.comes(0.5); }, 6.0);
            },
        })

        // It stops dead, on the first stroke of the line. What is left is the metal.
        .then([&on] { on.drums.ends = true; })

        .when([&on] { return !on.drums.playing; },
            [&on] {
                on.clash.strikes(2.4);
                on.high.strikes(1.2);
                on.ring.strikes(1.6);

                on.clash.goes();
                on.ring.comes(0.8);
            })

        .then([&on] { on.high.goes(); }, 6.0)
        .then([&on] { on.ring.goes(); }, 5.0)

        .wait(10.0)
        .forever();
}
