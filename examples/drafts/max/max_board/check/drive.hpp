#pragma once

/** Plays the board by script and says what came of it. */
struct Drive {
    uint32_t at {};
    std::vector<uint32_t> films;
    uint64_t before {};
    uint64_t last {};
    size_t seen_cards {};
    size_t held {};
    std::vector<Values> first;
    bool ok { true };

    void expect(bool is, std::string_view what)
    {
        ok = ok && is;
        std::cout << (is ? "PASS " : "FAIL ") << what << std::endl;
    }

    void step(Board& b, const std::shared_ptr<Core::Window>& window, const std::shared_ptr<Core::Window>& screen)
    {
        if (b.scenes.all.empty()) {
            return;
        }
        if (at > 60 && at < 660 && b.cards[0].begins != last) {
            last = b.cards[0].begins;
            std::cout << std::format("round: speeds {:.2f} {:.2f} {:.2f}  share {:.2f}  place {:.2f}", b.cards[0].shape.speed, b.cards[1].shape.speed, b.cards[2].shape.speed, b.cards[4].shape.share, b.cards[3].shape.place) << std::endl;
        }
        if (b.cards.size() != seen_cards) {
            seen_cards = b.cards.size();
            std::cout << "cards " << seen_cards << " at tick " << at << " grains selected " << b.grains->selected().size() << std::endl;
        }
        switch (++at) {
        case 60: {
            films.push_back(get_io_manager()->capture_window(window, "board.mp4", 60.0));
            films.push_back(get_io_manager()->capture_window(screen, "screen.mp4", 60.0));
            Common::SoundRenderConfig out;
            out.path = "heard.wav";
            expect(b.voiced->record(out), "the output is recorded");
            std::cout << "chunks " << b.chunks.all.size() << std::endl;
            expect(b.chunks.all.size() > 8, "the sound is in pieces");
            bool within = true;
            for (const Chunk& c : b.chunks.all) for (double v : c.values) within = within && v >= 0.0 && v <= 1.0;
            expect(within, "every value is between 0 and 1");
            std::cout << "scenes " << b.scenes.all.size() << " moments " << b.film->held() << " step " << b.film->step << std::endl;
            expect(b.scenes.all.size() >= 8, "the film is in stretches");
            double sum = 0.0;
            for (const Chunk& c : b.scenes.all) sum += c.length / b.sound->rate;
            expect(std::abs(sum - b.film->held() / b.film->rate()) < 0.1, "the stretches cover the film");
            expect(b.cards.size() == 7 && b.cords.size() == 17, "seven cards and seventeen cords");
            size_t linked = 0;
            for (const Card& c : b.cards) if (const auto* to = (*b.chunks.grains)[c.chunk].get(connected_to())) linked += to->size();
            expect(linked == 5, "sound cords are connections in the grain space");
            left_down(b, b.cards[0].at + glm::vec2(80, 90));
            left_up(b, b.hand);
            break;
        }
        case 150: for (const Card& c : b.cards) first.push_back(c.passes); break;
        case 660: {
            std::cout << "sounded " << b.sounded << std::endl;
            expect(b.sounded > 5, "the sound goes round");
            bool all = true, changed = false;
            for (size_t i = 0; i < 7; ++i) { all = all && b.cards[i].begins > 0; changed = changed || b.cards[i].passes != first[i]; }
            expect(all, "every card has sounded");
            expect(changed, "what is passed on changes as it goes round");
            const double want = std::exp2((b.cards[0].passes[1] - 0.5) * reach.octaves);
            expect(std::abs(std::log(b.cards[2].shape.speed / want)) < 0.7, "bright in one is fast in another");
            for (const Card& c : b.cards) std::cout << (c.film ? "  film " : "  sound ") << "chunk " << c.chunk << " level " << c.shape.level << " speed " << c.shape.speed << " place " << c.shape.place << " share " << c.shape.share << std::endl;
            {
                const double told = std::lerp(reach.quiet, reach.loud, b.cards[0].passes[0]);
                expect(std::abs(b.cards[5].shape.level - told) < 1.0e-6, "loud in the sound is light in the film");
                const double fast = std::exp2((b.cards[5].passes[0] - 0.5) * reach.octaves);
                expect(std::abs(b.cards[3].shape.speed - fast) < 1.0e-6, "movement in the film is speed in the sound");
                Shape twice;
                twice.speed = 2.0;
                const Chunk& scene = b.scenes.all[b.scenes.all.size() / 2];
                expect(as_shown(b.scenes, scene, twice)[0] >= scene.values[0], "a film run faster moves more");
            }
            held = b.cards.size();
            b.grains->select({ b.chunks.all.size() / 3 + 1 });
            break;
        }
        case 670: {
            expect(b.cards.size() == held + 1, "a grain taken in the grain view comes to the board");
            const size_t cords = b.cords.size();
            left_down(b, outlet(b.cards[1], Heard::ROUGH));
            left_move(b, { 700, 400 });
            left_up(b, inlet(b.cards.back(), Shaped::SPEED));
            expect(b.cords.size() == cords + 1 && b.cords.back().heard == Heard::ROUGH && b.cords.back().shapes == Shaped::SPEED, "a property is corded by hand");
            left_down(b, outlet(b.cards[1], {}));
            left_up(b, b.cards[held].at + glm::vec2(60, 50));
            expect(!b.cords.back().heard, "the sound is corded by hand");
            break;
        }
        case 700: {
            const size_t cards = b.cards.size();
            size_t free = 0;
            while (std::ranges::any_of(b.cards, [&](const Card& c) { return c.film && c.chunk == free; })) ++free;
            left_down(b, size.scenes + glm::vec2((free + 0.4F) * scene_step(b), 20));
            left_up(b, b.hand);
            expect(b.cards.size() == cards + 1 && b.cards.back().film, "a stretch pressed at the foot comes to the board");
            left_down(b, outlet(b.cards.back(), Heard::HIGH));
            left_up(b, inlet(b.cards[1], Shaped::PLACE));
            expect(b.cords.back().from == b.cards.size() - 1 && b.cords.back().to == 1, "a film is corded to a sound by hand");
            break;
        }
        case 900: expect(b.cards[held].begins > 0, "the new card is played into"); break;
        case 905: {
            const auto points = points_of(b, b.cords[0]);
            const size_t cords = b.cords.size();
            right_down(b, points[9]);
            expect(b.cords.size() == cords - 1, "a cord is pulled out");
            disconnect(b, [](const Cord& c) { return !c.heard; });
            break;
        }
        case 1080: before = b.sounded; break;
        case 1140: expect(b.sounded == before, "without sound cords it comes to rest"); break;
        case 1150: b.voiced->stop_recording(); for (auto id : films) get_io_manager()->stop_video_capture(id); break;
        case 1200: std::cout << (ok ? "ALL PASS" : "SOME FAILED") << std::endl; kill(getpid(), SIGINT); break;
        default: break;
        }
    }
};
