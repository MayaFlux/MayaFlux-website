#pragma once

/** Cords the board by script, for the film on the page, and writes down what was measured. */
struct Perform {
    struct Pull {
        double at;
        size_t from;
        std::optional<Heard> heard;
        size_t to;
        Shaped shapes {};
    };
    struct Bring {
        double at;
        float share; ///< Which stretch, as a share of the film
        glm::vec2 to;
    };

    static constexpr double pulls = 0.8;
    std::vector<Pull> cords {
        { 1.0, 0, {}, 1 }, { 2.0, 1, {}, 2 }, { 3.0, 2, {}, 3 }, { 4.0, 3, {}, 4 }, { 5.0, 4, {}, 0 },
        { 12.0, 1, Heard::BRIGHT, 0, Shaped::SPEED }, { 14.0, 0, Heard::BRIGHT, 2, Shaped::SPEED },
        { 16.0, 2, Heard::LONG, 4, Shaped::SHARE }, { 18.0, 4, Heard::LONG, 1, Shaped::SPEED },
        { 27.0, 0, {}, 5 }, { 28.5, 0, Heard::LOUD, 5, Shaped::LEVEL }, { 30.0, 1, Heard::BRIGHT, 5, Shaped::PLACE },
        { 35.0, 5, Heard::LOUD, 3, Shaped::SPEED },
        { 41.5, 3, {}, 6 }, { 43.0, 4, Heard::HIGH, 6, Shaped::SPEED }, { 44.5, 6, Heard::BRIGHT, 2, Shaped::LEVEL },
    };
    std::vector<Bring> scenes { { 25.0, 0.10F, { 440, 300 } }, { 39.5, 0.62F, { 770, 380 } } };
    uint32_t ticks {};
    std::vector<uint32_t> films;
    std::vector<std::string> log;
    std::vector<uint64_t> begun = std::vector<uint64_t>(12);
    uint64_t zero {};

    static void write(const Board& b)
    {
        std::ofstream out("measured.json");
        const auto list = [&](const Chunks& chunks, double rate) {
            out << "[";
            for (size_t i = 0; i < chunks.all.size(); ++i) {
                const Chunk& c = chunks.all[i];
                out << (i ? ",[" : "[") << c.from / rate << "," << c.length / rate;
                for (double v : c.logs) out << "," << v;
                out << "]";
            }
            out << "]";
        };
        out << "{\"sounds\":"; list(b.chunks, b.sound->rate);
        out << ",\"films\":"; list(b.scenes, b.sound->rate);
        out << ",\"start\":[";
        for (size_t i = 0; i < b.cards.size(); ++i) out << (i ? "," : "") << b.cards[i].chunk;
        out << "]}";
    }

    void step(Board& b, const std::shared_ptr<Core::Window>& window, const std::shared_ptr<Core::Window>& screen)
    {
        if (b.scenes.all.empty()) {
            return;
        }
        const double t = ++ticks / 60.0;
        const double before = (ticks - 1) / 60.0;
        const auto due = [&](double at) { return at > before && at <= t; };
        if (ticks == 1) {
            begin_with(b);
            disconnect(b, [](const Cord&) { return true; });
            write(b);
        }
        if (ticks == 2) {
            films = { get_io_manager()->capture_window(window, "board.mp4", 60.0), get_io_manager()->capture_window(screen, "screen.mp4", 60.0) };
            Common::SoundRenderConfig out;
            out.path = "heard.wav";
            static_cast<void>(b.voiced->record(out));
            zero = now();
        }
        for (const Pull& one : cords) {
            if (t < one.at || before > one.at + pulls) continue;
            const glm::vec2 a = outlet(b.cards[one.from], one.heard);
            const glm::vec2 c = inlet(b.cards[one.to], one.heard ? std::optional(one.shapes) : std::nullopt);
            const float x = std::clamp((t - one.at) / pulls, 0.0, 1.0);
            const glm::vec2 hand = glm::mix(a, c, x * x * (3.0F - 2.0F * x));
            if (due(one.at)) {
                b.pulling = Cord { .from = one.from, .heard = one.heard };
                b.hand = a;
            }
            left_move(b, hand);
            if (due(one.at + pulls)) left_up(b, c);
        }
        for (const Bring& one : scenes) {
            if (t < one.at || before > one.at + pulls) continue;
            const size_t which = one.share * b.scenes.all.size();
            const glm::vec2 from = size.scenes + glm::vec2((which + 0.4F) * scene_step(b), 20);
            const float x = std::clamp((t - one.at) / pulls, 0.0, 1.0);
            if (due(one.at)) left_down(b, from);
            left_move(b, glm::mix(from, one.to - b.grip, x * x * (3.0F - 2.0F * x)));
            if (due(one.at + pulls)) left_up(b, b.hand);
        }
        if (due(7.0)) press(b, 0);
        if (due(58.0)) disconnect(b, [](const Cord& c) { return !c.heard && c.from == 4; });
        for (size_t i = 0; i < b.cards.size(); ++i) {
            if (b.cards[i].begins != begun[i]) {
                begun[i] = b.cards[i].begins;
                std::cout << std::format("begins {:.2f} card {} speed {:.3f} level {:.3f} place {:.3f} part {:.3f}", (begun[i] - zero) / b.sound->rate, i, b.cards[i].shape.speed, b.cards[i].shape.level, b.cards[i].shape.place, b.cards[i].shape.share) << std::endl;
            }
        }
        if (due(63.0)) {
            b.voiced->stop_recording();
            for (auto id : films) get_io_manager()->stop_video_capture(id);
        }
        if (due(65.0)) kill(getpid(), SIGINT);
    }
};
