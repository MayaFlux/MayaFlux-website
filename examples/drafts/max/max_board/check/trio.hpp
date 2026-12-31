#pragma once

/** Films every window of the board at once, with one piece taken in each of them in turn, and writes down what each did. */
struct Trio {
    uint32_t ticks {};
    std::vector<uint32_t> films;
    std::vector<uint64_t> begun = std::vector<uint64_t>(48);
    uint64_t zero {};
    double zero_wall {};
    std::ofstream log { "trio.txt" }, times { "pictures.txt" };
    size_t from_space {}, from_voiced {};
    std::optional<size_t> last;

    static void send(const std::shared_ptr<Core::Window>& window, Core::WindowEventType type, Core::WindowEvent::EventData data)
    {
        Core::WindowEvent event;
        event.type = type;
        event.timestamp = 0.0;
        event.data = std::move(data);
        window->get_event_source().signal(event);
    }

    /** A hand on a window, at a place in its own units. */
    static void point(const std::shared_ptr<Core::Window>& window, glm::vec2 at, std::optional<bool> down = {})
    {
        const auto& info = window->get_create_info();
        const double x = (at.x * 0.5 + 0.5) * info.width, y = (0.5 - at.y * 0.5) * info.height;
        send(window, Core::WindowEventType::MOUSE_MOTION, Core::WindowEvent::MousePosData { x, y });
        if (down) {
            send(window, *down ? Core::WindowEventType::MOUSE_BUTTON_PRESSED : Core::WindowEventType::MOUSE_BUTTON_RELEASED,
                Core::WindowEvent::MouseButtonData { .button = int8_t(IO::MouseButtons::Left), .mods = {} });
        }
    }

    /** Where a chunk is on Voiced's lane of regions. */
    static glm::vec2 in_voiced(const Board& b, size_t chunk)
    {
        const auto lanes = b.voiced->view(b.sound);
        const auto lane = *lanes->area(Common::AudioLane::Regions);
        const Chunk& c = b.chunks.all[chunk];
        const auto [first, end] = b.sound->view;
        const float share = float(c.from + c.length * 0.5 - first) / float(end - first);
        return { glm::mix(lane.min.x, lane.max.x, share), 0.5F * (lane.min.y + lane.max.y) };
    }

    /** Where a chunk is in the space's window, as GrainView opens it: yaw 0.7, pitch 0.35, distance 4.6. */
    static glm::vec2 in_space(const Board& b, size_t chunk)
    {
        const auto extent = glm::vec2(b.grains->space()->extent());
        const glm::vec3 eye = 4.6F * glm::vec3(std::cos(0.35F) * std::sin(0.7F), std::sin(0.35F), std::cos(0.35F) * std::cos(0.7F));
        const auto view = Kinesis::view_from_frustum(glm::inverse(glm::lookAt(eye, glm::vec3(0.0F), glm::vec3(0.0F, 1.0F, 0.0F))),
            Kinesis::frustum_from_fov(0.9F, 1.0, 0.05F, 100.0F), extent.x / extent.y);
        const glm::vec4 at = view.projection * view.view * glm::vec4(b.grains->spot(chunk).value_or(glm::vec3(0.0F)), 1.0F);
        return glm::vec2(at) / at.w;
    }

    static bool free(const Board& b, size_t chunk)
    {
        return std::ranges::none_of(b.cards, [&](const Card& c) { return !c.film && c.chunk == chunk; });
    }

    /** A free point that stands well apart from the others, so that a hand can only mean that one. */
    static size_t apart(const Board& b)
    {
        size_t best = 0;
        float most = -1.0F;
        for (size_t i = 0; i < b.chunks.all.size(); ++i) {
            const glm::vec2 at = in_space(b, i);
            if (!free(b, i) || std::abs(at.x) > 0.5F || at.y < -0.1F || at.y > 0.6F || b.chunks.all[i].length < 0.35 * b.sound->rate) continue;
            float near = 9.0F;
            for (size_t k = 0; k < b.chunks.all.size(); ++k) if (k != i) near = std::min(near, glm::distance(at, in_space(b, k)));
            if (near > most) { most = near; best = i; }
        }
        return best;
    }

    enum Where { VOICED, SPACE, BOARD };
    struct Move { double from, to; Where where; glm::vec2 a, b; bool drag; };
    std::vector<Move> moves;
    std::array<std::shared_ptr<Core::Window>, 3> windows;

    void hand(double t, double before)
    {
        for (const Move& m : moves) {
            if (t < m.from || before > m.to) continue;
            const double x = std::clamp((t - m.from) / (m.to - m.from), 0.0, 1.0);
            const glm::vec2 at = glm::mix(m.a, m.b, float(x * x * (3.0 - 2.0 * x)));
            const bool first = m.from > before, last = m.to <= t;
            if (first && m.drag) point(windows[m.where], m.a, true);
            else if (last) { point(windows[m.where], m.b, !m.drag); if (!m.drag) point(windows[m.where], m.b, false); }
            else point(windows[m.where], at);
            hands << (now() - zero) << ' ' << int(m.where) << ' ' << at.x << ' ' << at.y << ' ' << m.drag << '\n';
        }
    }
    std::ofstream hands { "hands.txt" };

    void step(Board& b)
    {
        if (b.scenes.all.empty()) {
            return;
        }
        const double t = (int(++ticks) - 120) / 60.0, before = (int(ticks) - 121) / 60.0;
        const auto due = [&](double at) { return at > before && at <= t; };
        const auto on_board = [&](glm::vec2 pixel) { return to_ndc(pixel); };
        if (ticks == 1) {
            for (Card& card : b.cards) card.there = !card.film;
            disconnect(b, [&](const Cord& c) { return b.cards[c.from].film || b.cards[c.to].film; });
            windows = { b.voiced->surface().window(), b.grains->space()->window(), get_window_manager().find_window("Board") };
        }
        if (due(0.0)) {
            for (size_t i = 0; i < 3; ++i) films.push_back(get_io_manager()->capture_window(windows[i], std::format("w{}.mp4", i), 60.0));
            Common::SoundRenderConfig out;
            out.path = "heard.wav";
            static_cast<void>(b.voiced->record(out));
            zero = now();
            const glm::vec2 first = b.cards[0].at + glm::vec2(100, 60);
            moves.push_back({ 0.3, 1.0, BOARD, on_board(first + glm::vec2(200, 180)), on_board(first), false });
            from_space = apart(b);
            moves.push_back({ 9.0, 10.0, SPACE, in_space(b, from_space) + glm::vec2(-0.3F, -0.25F), in_space(b, from_space), false });
        }
        if (due(10.5)) {
            const bool there = b.cards.back().chunk == from_space && !b.cards.back().film;
            std::cout << (there ? "PASS" : "FAIL") << " pressed in the space, it is on the board" << std::endl;
            moves.push_back({ 12.0, 13.2, BOARD, on_board(outlet(b.cards[1], {})), on_board(b.cards.back().at + glm::vec2(20, 50)), true });
            from_voiced = b.chunks.all.size() * 0.86;
            while (!free(b, from_voiced) || b.chunks.all[from_voiced].length < 0.4 * b.sound->rate) --from_voiced;
            moves.push_back({ 16.5, 17.5, VOICED, in_voiced(b, from_voiced) + glm::vec2(-0.3F, 0.4F), in_voiced(b, from_voiced), false });
        }
        if (due(13.5)) {
            const auto* to = (*b.chunks.grains)[b.cards[1].chunk].get(connected_to());
            std::cout << (to && std::ranges::contains(*to, b.chunks.all[from_space].from, &std::pair<uint64_t, uint64_t>::first) ? "PASS" : "FAIL") << " corded by hand on the board, it is a connection of the grain" << std::endl;
        }
        if (due(18.2)) {
            const bool there = b.cards.back().chunk == from_voiced && !b.cards.back().film;
            std::cout << (there && b.cards.back().begins > zero + uint64_t(17 * b.sound->rate) ? "PASS" : "FAIL") << " pressed in Voiced, it is on the board and has started" << std::endl;
            moves.push_back({ 20.0, 21.2, BOARD, on_board(outlet(b.cards[b.cards.size() - 2], {})), on_board(b.cards.back().at + glm::vec2(20, 50)), true });
        }
        if (due(21.5)) std::cout << (b.cords.back().to == b.cards.size() - 1 && b.cords.size() == 12 ? "PASS" : "FAIL") << " and is corded in, " << b.cords.size() << " cords" << std::endl;
        hand(t, before);
        if (t >= 0.0 && t < 28.0) {
            times << (now() - zero) << ' ' << (b.sound->grain_taken ? int(b.sound->grain_taken->second) : -1) << '\n';
        }
        for (size_t i = 0; i < b.cards.size(); ++i) {
            if (b.cards[i].begins != begun[i]) {
                begun[i] = b.cards[i].begins;
                log << std::format("{:.4f} {:.4f} {} {} {:.3f}\n", (double(begun[i]) - zero) / b.sound->rate, (double(b.cards[i].ends) - zero) / b.sound->rate, i, b.cards[i].chunk, b.cards[i].shape.speed) << std::flush;
            }
        }
        if (due(28.0)) {
            b.voiced->stop_recording();
            for (auto id : films) get_io_manager()->stop_video_capture(id);
            std::ofstream out("places.txt"); // chunk, seconds, and where it is in Voiced, in the space and on the board
            for (size_t i = 0; i < b.chunks.all.size(); ++i) {
                const auto card = std::ranges::find_if(b.cards, [&](const Card& c) { return !c.film && c.chunk == i; });
                const glm::vec2 v = in_voiced(b, i), s = in_space(b, i), at = card == b.cards.end() ? glm::vec2(-1.0F) : card->at;
                out << i << ' ' << b.chunks.all[i].from / double(b.sound->rate) << ' ' << b.chunks.all[i].length / double(b.sound->rate) << ' ' << v.x << ' ' << v.y << ' ' << s.x << ' ' << s.y << ' ' << at.x << ' ' << at.y << '\n';
            }
        }
        if (due(30.0)) kill(getpid(), SIGINT);
    }
};
