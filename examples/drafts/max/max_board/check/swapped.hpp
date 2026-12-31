#pragma once

#include "alike.hpp"

/** Films the board as it begins, with its recording taken out and the other put in, and with the first one back. Chunks of the other are written with 1000 added. */
struct Swapped : Trio {
    static constexpr double lasts = 36.0;
    std::vector<Card> cards;
    std::vector<Cord> cords;
    std::ofstream swaps { "swaps.txt" };
    bool second {};
    uint64_t pressed {};

    static std::vector<size_t> chunks_of(const std::vector<Card>& cards)
    {
        std::vector<size_t> out;
        for (const Card& card : cards) if (!card.film) out.push_back(card.chunk);
        return out;
    }

    void same_board(const Board& b, const std::string& when) const
    {
        Alike::say(b.cords == cords, when + ": the same " + std::to_string(cords.size()) + " cords");
        Alike::say(b.cards.size() == cards.size() && std::ranges::equal(b.cards, cards, {}, &Card::at, &Card::at), when + ": every card where it was");
    }

    static void places(std::ofstream& out, const Recording& r, const Board& b, size_t add, const std::vector<Card>& cards)
    {
        const auto box = *b.voiced->view(r.sound)->area(Common::AudioLane::Regions);
        const auto [first, end] = r.sound->view;
        const auto extent = glm::vec2(r.grains->space()->extent());
        const glm::vec3 eye = 4.6F * glm::vec3(std::cos(0.35F) * std::sin(0.7F), std::sin(0.35F), std::cos(0.35F) * std::cos(0.7F));
        const auto view = Kinesis::view_from_frustum(glm::inverse(glm::lookAt(eye, glm::vec3(0.0F), glm::vec3(0.0F, 1.0F, 0.0F))),
            Kinesis::frustum_from_fov(0.9F, 1.0, 0.05F, 100.0F), extent.x / extent.y);
        for (size_t i = 0; i < r.chunks.all.size(); ++i) {
            const Chunk& c = r.chunks.all[i];
            const auto card = std::ranges::find_if(cards, [&](const Card& one) { return !one.film && one.chunk == i; });
            const glm::vec4 at = view.projection * view.view * glm::vec4(r.grains->spot(i).value_or(glm::vec3(0.0F)), 1.0F);
            const glm::vec2 lies = card == cards.end() ? glm::vec2(-1.0F) : card->at;
            out << i + add << ' ' << c.from / double(r.sound->rate) << ' ' << c.length / double(r.sound->rate) << ' '
                << glm::mix(box.min.x, box.max.x, float(c.from + c.length * 0.5 - first) / float(end - first)) << ' ' << 0.5F * (box.min.y + box.max.y) << ' '
                << at.x / at.w << ' ' << at.y / at.w << ' ' << lies.x << ' ' << lies.y << '\n';
        }
    }

    std::vector<Card> with_other;

    void step(Board& b)
    {
        if (b.scenes.all.empty() || !b.other.sound) return;
        const double t = (int(++ticks) - 180) / 60.0, before = (int(ticks) - 181) / 60.0;
        const auto due = [&](double at) { return at > before && at <= t; };
        if (due(0.0)) {
            windows = { b.voiced->surface().window(), b.grains->space()->window(), get_window_manager().find_window("Board") };
            const std::array all { windows[0], windows[1], windows[2], b.other.grains->space()->window() };
            for (size_t i = 0; i < all.size(); ++i) films.push_back(get_io_manager()->capture_window(all[i], std::format("w{}.mp4", i), 60.0));
            Common::SoundRenderConfig out;
            out.path = "heard.wav";
            static_cast<void>(b.voiced->record(out));
            zero = now();
            cards = b.cards;
            cords = b.cords;
            const glm::vec2 at = to_ndc(b.cards[0].at + glm::vec2(100, 60));
            moves.push_back({ 0.3, 1.0, BOARD, at + glm::vec2(0.3F, -0.4F), at, false });
        }
        for (const double at : { 12.0, 24.0 }) {
            if (due(at)) {
                pressed = now();
                Alike::key(windows[BOARD], IO::Keys::R);
                swaps << (now() - zero) << std::endl;
                second = !second;
            }
            if (due(at + 0.6)) {
                const std::string when = at < 20 ? "the horn is in" : "the poem is back";
                same_board(b, when);
                const auto is = chunks_of(b.cards), was = chunks_of(cards);
                Alike::say(std::set<size_t>(is.begin(), is.end()).size() == is.size(), when + ": no two cards have the same chunk");
                if (at > 20) Alike::say(is == was, when + ": every card found its own again");
                else with_other = b.cards;
                std::cout << when << ":"; for (size_t one : is) std::cout << ' ' << one; std::cout << std::endl;
                const bool sounds = std::ranges::any_of(b.cards, [&](const Card& c) { return !c.film && c.begins > pressed && c.begins < pressed + 0.4 * b.sound->rate; });
                Alike::say(sounds, when + ": it goes on within 0.4 s");
                Alike::say(b.voiced->active() == b.sound, when + ": Voiced works on it");
            }
        }
        hand(t, before);
        if (t >= 0.0 && t < lasts) times << (now() - zero) << ' ' << (b.sound->grain_taken ? int(b.sound->grain_taken->second + (second ? 1000 : 0)) : -1) << '\n';
        for (size_t i = 0; i < b.cards.size(); ++i) {
            if (b.cards[i].begins != begun[i]) {
                begun[i] = b.cards[i].begins;
                log << std::format("{:.4f} {:.4f} {} {} {:.3f}\n", (double(begun[i]) - zero) / b.sound->rate, (double(b.cards[i].ends) - zero) / b.sound->rate, i, b.cards[i].film ? 9999 : b.cards[i].chunk + (second ? 1000 : 0), b.cards[i].shape.speed) << std::flush;
            }
        }
        if (due(lasts)) {
            b.voiced->stop_recording();
            for (auto id : films) get_io_manager()->stop_video_capture(id);
            std::ofstream out("places.txt");
            places(out, b, b, 0, b.cards);
            places(out, b.other, b, 1000, with_other);
        }
        if (due(lasts + 2.0)) kill(getpid(), SIGINT);
    }
};
