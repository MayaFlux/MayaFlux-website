#pragma once

#include "swapped.hpp"

/**
 * Films two boards that are kept, and the ways between them, over both recordings. Run again in the same folder, it films nothing:
 * it opens what the first run kept, and compares. It writes over the first run's logs, so put those aside before.
 */
struct Keeping : Trio {
    static constexpr double lasts = 42.0;
    const bool again = std::filesystem::exists(board_file(2));
    std::ofstream swaps;
    bool second {};
    std::string text[3];

    static std::string said(const Board& b)
    {
        std::string out;
        for (const Card& card : b.cards) if (card.there) out += std::format("{}{} at {:.0f} {:.0f}; ", card.film ? "film " : "", card.chunk, card.at.x, card.at.y);
        out += "| ";
        std::vector<std::string> cords;
        for (const Cord& cord : b.cords) cords.push_back(std::format("{:.0f},{:.0f}>{:.0f},{:.0f}:{}{}", b.cards[cord.from].at.x, b.cards[cord.from].at.y, b.cards[cord.to].at.x, b.cards[cord.to].at.y, cord.heard ? int(*cord.heard) : -1, cord.heard ? int(cord.shapes) : 0));
        std::ranges::sort(cords);
        for (const auto& cord : cords) out += cord + " ";
        return out;
    }

    /** How high the strip of every chunk lies in Voiced, which moves up when an answer has one of its own under it. */
    static float strip(const Board& b)
    {
        const auto box = *b.voiced->view(b.sound)->area(Common::AudioLane::Regions);
        return box.max.y - (box.max.y - box.min.y) / float(b.sound->grains.size()) / 2.0F;
    }

    static IO::Keys digit(int n) { return static_cast<IO::Keys>(std::to_underlying(IO::Keys::N0) + n); }

    void reopen(Board& b, double t, double before)
    {
        const auto due = [&](double at) { return at > before && at <= t; };
        const auto board = get_window_manager().find_window("Board");
        for (int n : { 1, 2 }) {
            if (due(n)) Alike::key(board, digit(n));
            if (due(n + 0.5)) {
                std::ifstream in(std::format("said{}.txt", n));
                std::string was;
                std::getline(in, was);
                Alike::say(!was.empty() && said(b) == was, std::format("another run opens board {} just as it was kept", n));
            }
        }
        if (due(3.0)) kill(getpid(), SIGINT);
    }

    void step(Board& b)
    {
        if (b.scenes.all.empty()) return;
        const double t = (int(++ticks) - 180) / 60.0, before = (int(ticks) - 181) / 60.0;
        if (again) return reopen(b, t, before);
        const auto due = [&](double at) { return at > before && at <= t; };
        if (due(0.0)) {
            swaps.open("swaps.txt");
            windows = { b.voiced->surface().window(), b.grains->space()->window(), get_window_manager().find_window("Board") };
            const std::array all { windows[0], windows[1], windows[2], b.other.grains->space()->window() };
            for (size_t i = 0; i < all.size(); ++i) films.push_back(get_io_manager()->capture_window(all[i], std::format("w{}.mp4", i), 60.0));
            Common::SoundRenderConfig out;
            out.path = "heard.wav";
            static_cast<void>(b.voiced->record(out));
            zero = now();
            const glm::vec2 at = to_ndc(b.cards[0].at + glm::vec2(100, 60));
            moves.push_back({ 0.3, 1.0, BOARD, at + glm::vec2(0.3F, -0.4F), at, false });
        }
        const auto keep_as = [&](int n) {
            Alike::key(windows[BOARD], IO::Keys::K);
            text[n] = said(b);
            std::ofstream(std::format("said{}.txt", n)) << text[n];
            Alike::say(std::filesystem::exists(board_file(n)), std::format("board {} is a file", n));
        };
        if (due(8.0)) keep_as(1);
        if (due(9.0)) { silence(b); disconnect(b, [](const Cord&) { return true; }); for (Card& card : b.cards) card.there = card.chunk == 11 && !card.film; Alike::key(windows[BOARD], IO::Keys::A); }
        if (due(16.0)) keep_as(2);
        for (const auto [at, n] : { std::pair { 18.0, 1 }, std::pair { 24.0, 2 }, std::pair { 36.0, 1 } }) {
            if (due(at)) Alike::key(windows[BOARD], digit(n));
            if (due(at + 0.4) && !second) Alike::say(said(b) == text[n], std::format("board {} is back as it was kept", n));
        }
        if (due(30.0)) {
            Alike::key(windows[BOARD], IO::Keys::R);
            swaps << (now() - zero) << std::endl;
            second = true;
        }
        if (due(36.5)) Alike::say(b.cords.size() == 17 && b.cards.size() == 7 && said(b) != text[1], "board 1 lies over the horn, with other pieces under the same cords");
        hand(t, before);
        if (t >= 0.0 && t < lasts) {
            const auto lit = b.sound->grain_taken ? std::optional(b.sound->grain_taken->second) : std::nullopt;
            const auto card = std::ranges::find_if(b.cards, [&](const Card& one) { return one.there && !one.film && lit == one.chunk; });
            times << (now() - zero) << ' ' << (lit && card != b.cards.end() ? int(*lit + (second ? 1000 : 0)) : -1) << ' ' << (card == b.cards.end() ? glm::vec2(-1.0F) : card->at).x << ' ' << (card == b.cards.end() ? glm::vec2(-1.0F) : card->at).y << ' ' << strip(b) << '\n';
        }
        for (size_t i = 0; i < b.cards.size(); ++i) {
            if (b.cards[i].begins != begun[i]) {
                begun[i] = b.cards[i].begins;
                if (begun[i] > zero) log << std::format("{:.4f} {:.4f} {} {} {:.3f}\n", (double(begun[i]) - zero) / b.sound->rate, (double(b.cards[i].ends) - zero) / b.sound->rate, i, b.cards[i].film ? 9999 : b.cards[i].chunk + (second ? 1000 : 0), b.cards[i].shape.speed) << std::flush;
            }
        }
        if (due(lasts)) {
            b.voiced->stop_recording();
            for (auto id : films) get_io_manager()->stop_video_capture(id);
            std::ofstream out("places.txt");
            Swapped::places(out, b.other, b, 0, {});
            Swapped::places(out, b, b, 1000, {});
        }
        if (due(lasts + 2.0)) kill(getpid(), SIGINT);
    }
};
