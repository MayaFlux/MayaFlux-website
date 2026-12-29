#pragma once

#include "calls.hpp"

/**
 * @brief What happens when nobody is at the board.
 *
 * It says who calls and what is waited for, and not how long that takes. A call may be answered or
 * not, and the piece goes on when it is over.
 */
inline void write_score(Kriya::EventChain& score, Board& on)
{
    const auto nobody = [&on] { return on.busy() == 0; };
    const auto call = [&on](int from, int to) { return [&on, from, to] { dial(on, from, to); }; };
    const auto cut = [&on](int one, int other) {
        return [&on, one, other] {
            if (const int which = call_between(on, one, other); which >= 0) {
                on.cut(which);
            }
        };
    };
    const auto talk = [&on](int one, int other) { // or have given up
        return [&on, one, other] {
            const int which = call_between(on, one, other);
            return which < 0 || on.calls[which].talking;
        };
    };

    // Two who are near to each other.
    score.then([&on] { on.relents = false; }).wait(1.2).then(call(0, 1)).when(nobody, {});

    // One who does not answer. Under the waiting two others, who are cut off in the middle of a
    // word, and called again, and go on with it.
    score.wait(1.6).then(call(2, 4)).wait(4.5).then(call(1, 3)).when(talk(1, 3), {});
    score.wait(3.4).then(cut(1, 3)).wait(2.8).then(call(3, 1)).when(talk(1, 3), {});
    score.wait(4.0).then(call(0, 3)).when(nobody, {});

    // Everybody wants the same one. Then one wants everybody.
    score.wait(2.4).then([&on] { all_ask(on, 0); }).wait(13.0);
    score.then([&on] { asks_all(on, 3); }).wait(6.0).then([&on] { all_ask(on, 2); });
    score.wait(9.0).then([&on] { cut_all(on); });

    // What is left of it. Then the one who never answered calls.
    score.wait(5.0).then(call(4, 0)).when(nobody, {});
    score.wait(6.0);
}
