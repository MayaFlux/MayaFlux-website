#pragma once

#include "keeping.hpp"

/** Nothing is filmed: how many windows the program opens, before the other recording is asked for and after. For the program as it is, so it is run with WHOLE=1. */
struct Sight : Trio {
    void step(Board& b)
    {
        if (b.scenes.all.empty()) return;
        const double t = (int(++ticks) - 180) / 60.0, before = (int(ticks) - 181) / 60.0;
        const auto due = [&](double at) { return at > before && at <= t; };
        const auto open = [] { return get_window_manager().get_windows().size(); };
        if (due(0.0)) {
            Alike::say(open() == 5 && !b.other.grains, std::format("{} windows to begin with, and none of the horn's", open()));
            press(b, 0);
        }
        for (const double at : { 3.0, 6.0, 9.0 }) {
            if (due(at)) {
                zero = now();
                const auto began = std::chrono::steady_clock::now();
                Alike::key(get_window_manager().find_window("Board"), IO::Keys::R);
                std::cout << "changed in " << std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - began).count() << " ms" << std::endl;
            }
            if (due(at + 1.5)) {
                Alike::say(open() == 7 && b.grains, std::format("changed at {:.0f} s, there are {} windows", at, open()));
                Alike::say(std::ranges::any_of(b.cards, [&](const Card& c) { return !c.film && c.begins > zero; }), "and it goes on");
                size_t linked = 0;
                for (const Card& c : b.cards) if (!c.film) if (const auto* to = (*b.chunks.grains)[c.chunk].get(connected_to())) linked += to->size();
                Alike::say(linked == 5, "and its white cords are lines in the space");
            }
        }
        if (due(11.5)) kill(getpid(), SIGINT);
    }
};
