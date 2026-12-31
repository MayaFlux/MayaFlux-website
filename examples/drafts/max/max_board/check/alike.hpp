#pragma once

#include "trio.hpp"

/** Films one question and then a question about its answer, with the same hands as Trio. */
struct Alike : Trio {
    static constexpr size_t first = 11, second = 47;
    static constexpr double lasts = 32.0;
    std::ofstream lanes { "lanes.txt" };
    std::array<float, 5> lane {};
    std::vector<double> asked;

    static void say(bool is, const std::string& what) { std::cout << (is ? "PASS " : "FAIL ") << what << std::endl; }

    static size_t card_of(const Board& b, size_t chunk)
    {
        return std::ranges::find_if(b.cards, [&](const Card& c) { return !c.film && c.there && c.chunk == chunk; }) - b.cards.begin();
    }

    static void key(const std::shared_ptr<Core::Window>& window, IO::Keys which)
    {
        for (const auto type : { Core::WindowEventType::KEY_PRESSED, Core::WindowEventType::KEY_RELEASED }) {
            send(window, type, Core::WindowEvent::KeyData { .key = int16_t(which), .scancode = 0, .mods = {} });
        }
    }

    void answered(const Board& b, size_t about, const std::string& name)
    {
        const auto question = std::ranges::find(b.questions, about, &Question::about);
        const bool there = question != b.questions.end() && question->grains;
        say(there && question->alike.size() == 6 && question->alike.front() == about, name + ": five are found, and the one asked about is first");
        if (!there) return;
        std::cout << "answer " << about << ":";
        for (size_t one : question->alike) std::cout << ' ' << one;
        std::cout << std::endl;
        say(b.sound->grains.back().second == question->grains, name + ": the answer is a list on the sound, " + b.sound->grains.back().first);
        say(std::ranges::all_of(question->alike, [&](size_t one) { return card_of(b, one) < b.cards.size(); }), name + ": all of them are on the board");
        bool clear = true;
        for (const Card& one : b.cards) for (const Card& two : b.cards) if (&one != &two && one.there && two.there && glm::all(glm::lessThan(glm::abs(one.at - two.at), size.card))) clear = false;
        say(clear, name + ": no card lies on another");
    }

    void step(Board& b)
    {
        if (b.scenes.all.empty()) return;
        const double t = (int(++ticks) - 120) / 60.0, before = (int(ticks) - 121) / 60.0;
        const auto due = [&](double at) { return at > before && at <= t; };
        const auto over = [&](size_t chunk) { return to_ndc(b.cards[card_of(b, chunk)].at + glm::vec2(100, 60)); };
        if (ticks == 1) {
            disconnect(b, [](const Cord&) { return true; });
            for (Card& card : b.cards) card.there = false;
            windows = { b.voiced->surface().window(), b.grains->space()->window(), get_window_manager().find_window("Board") };
        }
        if (due(0.0)) {
            for (size_t i = 0; i < 3; ++i) films.push_back(get_io_manager()->capture_window(windows[i], std::format("w{}.mp4", i), 60.0));
            Common::SoundRenderConfig out;
            out.path = "heard.wav";
            static_cast<void>(b.voiced->record(out));
            zero = now();
            moves.push_back({ 0.6, 1.6, VOICED, in_voiced(b, first) + glm::vec2(0.3F, 0.4F), in_voiced(b, first), false });
        }
        if (due(2.4)) {
            say(card_of(b, first) < b.cards.size(), "pressed in Voiced, it lies on the board");
            const glm::vec2 to = over(first);
            for (auto [from, till] : { std::pair { 3.2, 4.2 }, std::pair { 4.2, 5.0 } }) moves.push_back({ from, till, BOARD, till > 4.5 ? to : to + glm::vec2(0.35F, -0.5F), to + glm::vec2(0.0F, till > 4.5 ? 0.0F : 0.001F), true });
        }
        if (due(4.6)) key(windows[BOARD], IO::Keys::A);
        if (due(6.5)) answered(b, first, "asked");
        if (due(16.0)) {
            const glm::vec2 to = over(second);
            moves.push_back({ 16.2, 17.2, BOARD, to + glm::vec2(0.3F, 0.5F), to, true });
        }
        if (due(17.6)) key(windows[BOARD], IO::Keys::A);
        if (due(19.5)) answered(b, second, "asked again");
        for (const Move& m : moves) { // hover only: the board is looked at, not pressed
            if (m.where != BOARD || t < m.from || before > m.to) continue;
            const double x = std::clamp((t - m.from) / (m.to - m.from), 0.0, 1.0);
            const glm::vec2 at = glm::mix(m.a, m.b, float(x * x * (3.0 - 2.0 * x)));
            point(windows[BOARD], at);
            hands << (now() - zero) << " 2 " << at.x << ' ' << at.y << " 0\n";
        }
        const auto all = std::exchange(moves, {});
        for (const Move& m : all) if (m.where == VOICED) moves.push_back(m);
        hand(t, before);
        moves = all;

        const auto box = *b.voiced->view(b.sound)->area(Common::AudioLane::Regions);
        const std::array<float, 5> is { box.min.x, box.min.y, box.max.x, box.max.y, float(b.sound->grains.size()) };
        if (t >= 0.0 && is != lane) {
            lane = is;
            lanes << (now() - zero) << ' ' << is[0] << ' ' << is[1] << ' ' << is[2] << ' ' << is[3] << ' ' << is[4] << std::endl;
        }
        if (t >= 0.0 && t < lasts) times << (now() - zero) << ' ' << (b.sound->grain_taken ? int(taken_chunk(b).value_or(999)) : -1) << '\n';
        for (size_t i = 0; i < b.cards.size(); ++i) {
            if (b.cards[i].begins != begun[i]) {
                begun[i] = b.cards[i].begins;
                log << std::format("{:.4f} {:.4f} {} {} {:.3f}\n", (double(begun[i]) - zero) / b.sound->rate, (double(b.cards[i].ends) - zero) / b.sound->rate, i, b.cards[i].chunk, b.cards[i].shape.speed) << std::flush;
            }
        }
        if (due(lasts)) {
            b.voiced->stop_recording();
            for (auto id : films) get_io_manager()->stop_video_capture(id);
            std::ofstream out("places.txt"), questions("questions.txt");
            for (size_t i = 0; i < b.chunks.all.size(); ++i) {
                const size_t card = card_of(b, i);
                const glm::vec2 v = in_voiced(b, i), s = in_space(b, i), at = card < b.cards.size() ? b.cards[card].at : glm::vec2(-1.0F);
                out << i << ' ' << b.chunks.all[i].from / double(b.sound->rate) << ' ' << b.chunks.all[i].length / double(b.sound->rate) << ' ' << v.x << ' ' << v.y << ' ' << s.x << ' ' << s.y << ' ' << at.x << ' ' << at.y << '\n';
            }
            for (const Question& q : b.questions) { for (size_t one : q.alike) questions << one << ' '; questions << '\n'; }
            // A piece of an answer, pressed in the answer's own strip
            const auto& [first_frame, end] = b.sound->view;
            const auto strips = b.sound->grains.size();
            const size_t chunk = b.questions.back().alike[2];
            const Chunk& c = b.chunks.all[chunk];
            const float x = glm::mix(box.min.x, box.max.x, float(c.from + c.length * 0.5 - first_frame) / float(end - first_frame));
            const float y = box.max.y - (strips - 0.5F) / strips * (box.max.y - box.min.y);
            silence(b);
            b.lit.reset();
            point(windows[VOICED], { x, y }, true);
            point(windows[VOICED], { x, y }, false);
            asked = { double(chunk), double(now()) };
        }
        if (due(lasts + 1.0)) say(b.cards[card_of(b, size_t(asked[0]))].begins > uint64_t(asked[1]), "a piece pressed in the answer's strip plays on the board");
        if (due(lasts + 2.0)) kill(getpid(), SIGINT);
    }
};
