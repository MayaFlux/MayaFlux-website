#pragma once

/** Plays the bench by script and says what came of it. */
struct Drive {
    uint32_t at {};
    uint32_t film_id {};
    uint32_t voiced_id {};
    bool ok { true };

    void expect(bool held, std::string_view what)
    {
        ok = ok && held;
        std::cout << (held ? "PASS " : "FAIL ") << what << std::endl;
    }

    void step(Bench& b, const std::shared_ptr<Core::Window>& window, const std::string& out)
    {
        if (!b.film->whole) {
            return;
        }
        const auto sound = b.first;
        const auto ring = [](float turn) {
            return place.picture.at + place.picture.size * (glm::vec2(0.5F) + 0.22F * glm::vec2(std::cos(turn), std::sin(turn)));
        };
        switch (++at) {
        case 1:
            sound->volume = 0.15;
            film_id = get_io_manager()->capture_window(window, out, 60.0);
            voiced_id = get_io_manager()->capture_window(b.voiced->surface().window(), "voiced.mp4", 60.0);
            std::cout << "moments " << b.film->held() << " step " << b.film->step << " length " << sound->length << std::endl;
            expect(b.film->held() > 100, "the film is held");
            expect(!sound->curves.empty(), "movement is a curve in Voiced");
            sound->position = sound->length / 4;
            break;
        case 30: right_down(b, ring(0.0F)); break;
        case 120: {
            right_up(b, ring(6.2F));
            expect(sound->marked && sound->marked->regions.size() == 1, "drawing on the picture marks in Voiced");
            if (sound->marked && !sound->marked->regions.empty()) {
                const auto& made = sound->marked->regions[0];
                const double lasted = (made.end_coordinates[0] - made.start_coordinates[0]) / sound->rate;
                std::cout << "drawn for " << lasted << " s" << std::endl;
                expect(made.get<Outline>(), "the outline is on the find");
                expect(lasted > 0.8 && lasted < 2.2, "it lasts as long as the drawing did");
            }
            break;
        }
        case 140:
            right_down(b, { 200, 650 });
            right_move(b, { 300, 650 });
            right_up(b, { 300, 650 });
            expect(sound->marked->regions.size() == 2, "a stretch of the strip marks too");
            b.voiced->select(sound->length / 2, sound->length / 2 + 48000);
            b.voiced->mark();
            break;
        case 145: expect(b.row.size() == 3, "a mark made in Voiced is in the row"); break;
        case 150:
            for (const auto& [from, to] : where_it_moves(*b.film, sound->rate)) mark(b, from, to);
            std::cout << "movement found " << sound->marked->regions.size() - 3 << std::endl;
            expect(sound->marked->regions.size() > 3, "movement is found");
            break;
        case 200: {
            order_by(b, [&b](const Find& one) { return loudness(b, one); });
            break;
        }
        case 202: {
            bool rising = true;
            for (size_t i = 1; i < b.row.size(); ++i) rising = rising && loudness(b, b.row[i - 1]) <= loudness(b, b.row[i]);
            expect(rising, "the row is ordered by loudness and stays so");
            const Find last = b.row.back();
            const auto from = cell(b.row.size() - 1, b.row.size());
            left_down(b, from.at + from.size * 0.5F);
            expect(sound->taken && sound->taken->first == last.list && sound->taken->second == last.index, "a press takes it in Voiced");
            expect(b.heard.has_value(), "and it sounds");
            break;
        }
        case 230: {
            const Find last = b.row.back();
            left_up(b, cell(0, b.row.size()).at + 5.0F);
            expect(b.row.front() == last, "dragging moves it to the front");
            break;
        }
        case 235: hear(b, 0); b.onward = true; break;
        case 420: expect(b.heard.value_or(0) > 0 || b.row.front().span().second - b.row.front().span().first > 140000, "the row goes on to the next"); hush(b); put_together(b); break;
        case 540: {
            const auto now = b.sound();
            expect(now != sound && b.made.contains(now), "the row put together is the active sound");
            expect(!b.made.empty() && now->length > 0, "and it has a length");
            b.sound()->volume = 0.15;
            b.voiced->play();
            break;
        }
        case 660: expect(b.voiced->playing() && frame_now(b) > 20000, "it plays, and the film is with it"); b.voiced->stop(); get_io_manager()->stop_video_capture(film_id); get_io_manager()->stop_video_capture(voiced_id); break;
        case 720: std::cout << (ok ? "ALL PASS" : "SOME FAILED") << std::endl; kill(getpid(), SIGINT); break;
        default:
            if (at > 30 && at < 120) right_move(b, ring((at - 30) * 6.2F / 90.0F));
        }
    }
};
