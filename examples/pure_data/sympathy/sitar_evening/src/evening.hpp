#pragma once

#include "phrase.hpp"
#include "players.hpp"
#include "skins.hpp"

/**
 * @brief One phrase, and what becomes of it in an evening.
 *
 * It is found, tone by tone, before there is any time to count. Then there is a round, and it is
 * the way into every sam. It is turned over, quicker and quicker, into another raga. They trade it
 * in shorter and shorter parts, and say it three times together, and stop.
 */
struct Evening {
    enum class Part { Finding, Meeting, Growing, Trading, Thrice, Quiet };

    Players players;
    Skins skins;
    Turns turns;
    size_t raga = 0;
    Line phrase; ///< Four beats, and the last tone is where it lands
    std::atomic<bool> held {}; ///< You have the reed
    std::atomic<double> hand { 0.0 }; ///< and this is where on it you are
    std::vector<double> said; ///< What you have said with it, a hundred times a second
    float hit = 0.0F; ///< How hard a skin has just been struck
    Part part = Part::Finding;
    int count = 0; ///< Rounds of this part, or tries at finding it

    double place = 0.0, planned = 0.0; ///< Beats: gone, and thought of so far
    double beat = 1.0, wants = 1.0; ///< Seconds in one, and where that is going
    double sam = 0.0; ///< The place of the last one
    std::multimap<double, std::function<void(double)>> due; ///< Told how many samples to wait
    double pull = 0.0, pulls = 0.0; ///< The pitch of the pulled string, and where it is going
    double drone = 0.585; ///< The other tone of it
    size_t turn = 0;

    Evening()
    {
        const double p = height(7, 0), m = height(5, 0), g = height(3, 0);
        phrase = { { p, 0.5 }, { p, 0.5 }, { m, 0.5 }, { g, 0.5 }, { m, 0.5 }, { g, 0.5 },
            { 0.0, 1.0 } };
        begin();
    }

    /** @brief Everybody is quiet, and somebody has a phrase. */
    void begin()
    {
        due.clear();
        raga = 0;
        turns.ladder = pitches(ragas[raga], Way::Either);
        phrase = turns.settle(phrase);
        part = Part::Finding;
        count = 0;
        place = planned = sam = 0.0;
        beat = wants = 1.0;
        drone = 0.585;
        tune();
    }

    // Playing

    double hz(double pitch) const { return 293.7 * std::exp2(pitch); }

    void at(double when, std::function<void(double)> does) { due.emplace(when, std::move(does)); }

    /** @brief The reed says a line. Long tones are slid into, and short ones are landed on. */
    void blows(const Line& line, double from, double how, double slides = 0.13)
    {
        for (const auto& note : line) {
            at(from, [=, this](double) {
                auto& reed = players.reed;
                if (held) {
                    return;
                }
                const bool lands = note.beats * beat < 0.24;
                reed.slides = slides;
                if (note.rests) {
                    reed.blow(0.0);
                    return;
                }
                if (reed.breath <= 0.0) {
                    reed.pitch = hz(note.pitch - 0.02);
                    reed.blow(how);
                }
                reed.go(hz(note.pitch), lands);
            });
            from += note.beats;
        }
        at(from - 0.04, [this](double) {
            if (!held) {
                players.reed.blow(0.0);
            }
        });
    }

    /** @brief The sitar says a line. Long tones are pulled from one to the next on one string. */
    void plucks(const Line& line, double from, double how)
    {
        for (size_t i = 0; i < line.size(); ++i) {
            const Note note = line[i];
            const double next = i + 1 < line.size() && !line[i + 1].rests ? line[i + 1].pitch : 9.0;
            const double stroke = how * (i % 2 == 0 ? 1.0 : 0.74) * get_uniform_random(0.92, 1.0);
            if (!note.rests) {
                at(from, [=, this](double after) {
                    if (note.beats * beat < 0.3) {
                        players.tones[turns.rung(note.pitch)]->pluck(stroke, after);
                    } else {
                        pull = pulls = note.pitch;
                        for (auto* string : players.pulled) {
                            string->pluck(0.62 * stroke, after);
                        }
                    }
                });
                if (note.beats * beat >= 0.3 && std::abs(next - note.pitch) < 0.35) {
                    at(from + 0.62 * note.beats, [=, this](double) { pulls = next; });
                }
            }
            from += note.beats;
        }
    }

    /** @brief Teental on the two skins: dha dhin dhin dha. In the third part the left is still. */
    void theka(double from, double how)
    {
        for (int i = 0; i < 16; ++i) {
            const bool rim = i % 4 == 0 || i % 4 == 3, hollow = i >= 9 && i < 13;
            const double hard = how * (i == 0 ? 1.0 : i % 4 == 0 ? 0.85 : 0.65);
            at(from + i, [=, this](double) {
                rim ? skins.na(hard) : skins.tin(hard);
                hit = std::max<float>(hit, hard);
                if (!hollow) {
                    skins.ge(0.8 * hard);
                }
            });
            if (beat < 0.3 && i % 4 == 3) {
                at(from + i + 0.5, [=, this](double) { skins.te(0.7 * hard); });
            }
        }
    }

    void hums(double from, double until, double apart)
    {
        for (int i = 0; from < until; from += apart, ++i) {
            const size_t which = std::array { 0, 1, 1, 2 }[i % 4];
            at(from, [=, this](double after) { players.drone[which]->pluck(0.2, after); });
        }
    }

    // What happens

    void think()
    {
        const double from = planned;
        switch (part) {
        case Part::Finding: find(from); break;
        case Part::Meeting: meet(from); break;
        case Part::Growing: grow(from); break;
        case Part::Trading: trade(from); break;
        case Part::Thrice: thrice(from); break;
        case Part::Quiet: planned += 16.0; break;
        }
    }

    void next(Part then, int rounds)
    {
        if (++count >= rounds) {
            part = then;
            count = 0;
        }
    }

    /** @brief From its end backwards, one tone more each time, and the sitar says it after. */
    void find(double from)
    {
        if (count == 0) {
            planned += 2.2;
            hums(from, from + 2.2, 0.9);
            from = planned;
        }
        Line said { { turns.step(phrase.back().pitch, -1), 0.5 } };
        const Line known = turns.tail(phrase, count < 3 ? count + 2 : 9);
        for (const auto& note : known) {
            said.push_back({ note.pitch, get_uniform_random(0.45, 0.9) });
        }
        said[1].beats = 1.3; // the new one, and it is looked at for longer
        said.back().beats = 1.8;
        blows(said, from, 0.5, 0.06);
        const double answer = from + length(said) + 0.1;
        Line after(known.begin(), known.begin() + std::min<size_t>(3, known.size()));
        for (auto& note : after) {
            note.beats = 0.6;
        }
        after.back().beats = 1.2;
        plucks(after, answer, 0.8);
        planned = answer + length(after) + 0.7;
        hums(from, planned, 0.9);
        next(Part::Meeting, 4);
    }

    /** @brief There is a round, and the phrase is the way into it. */
    void meet(double from)
    {
        if (count == 0) {
            at(from - 1e-6, [this](double) { beat = wants = 0.36; });
        }
        wants = 0.36 - 0.025 * count;
        round(from, 0.32 + 0.1 * count);
        if (count == 1) {
            blows(turns.speak(slow(phrase), 11.0, 1, 0.5), from + 0.5, 0.52);
        } else if (count == 2) {
            plucks(turns.speak(phrase, 11.0, 2, 0.5), from + 1.0, 0.75);
        } else if (count == 3) {
            blows(turns.climb(phrase, 7.0), from, 0.52);
            plucks(turns.speak(phrase, 5.0, 2, 0.5), from + 7.0, 0.75);
        }
        next(Part::Growing, 4);
    }

    /** @brief Quicker, further away from it each time, and into the other raga. */
    void grow(double from)
    {
        wants = std::max(0.17, 0.27 - 0.017 * count);
        round(from, 0.62 + 0.04 * count);
        const double least = wants > 0.25 ? 0.25 : 0.5;
        const double half = count % 3 == 1 ? 8.0 : count % 3 == 2 ? 5.0 : 6.0;
        const Line first = count % 2 == 1 ? turns.climb(phrase, half)
                                          : turns.speak(phrase, half, 1 + count, least);
        const Line second = turns.speak(phrase, 12.0 - half, 2 + count, least);
        if (count % 2 == 0) {
            blows(first, from, 0.54);
            plucks(second, from + half, 0.85);
        } else {
            plucks(first, from, 0.85);
            blows(second, from + half, 0.54);
        }
        if (count == 3) {
            at(from + 16.0, [this](double) { cross(2); });
        }
        next(Part::Trading, 7);
    }

    /** @brief One says, the other says it back another way. Eight beats, then four, then two. */
    void trade(double from)
    {
        wants = 0.155;
        const double each = 8.0 / (1 << count);
        theka(from, 0.85);
        hums(from, from + 16.0, 4.0);
        Line said;
        for (int i = 0; i * each < 16.0; ++i) {
            if (i % 2 == 0) {
                said = turns.speak(some(phrase, each), each, 2 + count, 0.5);
                plucks(said, from + i * each, 0.95);
            } else {
                blows(turns.turn(said, 1, 0.5), from + i * each, 0.56);
            }
        }
        planned += 16.0;
        next(Part::Thrice, 3);
    }

    /** @brief Three times, together, and the last tone of the third is sam. */
    void thrice(double from)
    {
        const double lands = length(phrase) - phrase.back().beats;
        const double apart = (16.0 - lands) / 2.0;
        for (int i = 0; i < 3; ++i) {
            Line said = phrase;
            said.back().beats = i == 2 ? 22.0 : 1.0;
            blows(said, from + i * apart, 0.58);
            plucks(phrase, from + i * apart, 1.0);
            at(from + i * apart + lands, [this](double) {
                skins.na(1.0);
                skins.ge(1.0);
            });
        }
        at(from + 16.0, [this](double after) {
            for (auto* string : players.drone) {
                string->pluck(0.4, after);
            }
        });
        planned += 48.0;
        part = Part::Quiet;
    }

    // The round

    void round(double from, double how)
    {
        at(from, [=, this](double) { sam = from; });
        theka(from, how);
        hums(from, from + 16.0, beat > 0.25 ? 2.0 : 4.0);
        plucks(phrase, from + 16.0 - length(phrase), 0.95);
        planned = from + 16.0;
    }

    Line slow(Line line) const
    {
        for (auto& note : line) {
            note.beats *= 1.5;
        }
        return line;
    }

    /** @brief As much of the end of it as there is room for. */
    Line some(const Line& line, double beats) const
    {
        Line found;
        for (auto note = line.rbegin(); note != line.rend(); ++note) {
            if (length(found) + note->beats <= beats + 0.01) {
                found.insert(found.begin(), *note);
            }
        }
        found.back().beats = std::min(found.back().beats, 0.5);
        return found;
    }

    /** @brief The other raga. What they share stays, and everything else slides to it. */
    void cross(size_t to)
    {
        raga = to;
        turns.ladder = pitches(ragas[raga], Way::Either);
        phrase = turns.settle(phrase);
        drone = height(5, 0);
        tune();
    }

    void tune()
    {
        for (size_t i = 0; i < players.tones.size(); ++i) {
            const size_t rung = std::min(i, turns.ladder.size() - 1);
            players.tones[i]->tune(hz(turns.ladder[rung]));
        }
    }

    // Your breath

    /** @brief The reed is yours for as long as you hold, and slides or lands as your hand does. */
    void lend()
    {
        auto& reed = players.reed;
        const double tone = turns.step(hand, 0), off = hand - tone;
        const double lean = tone + off * glm::smoothstep(0.03, 0.09, std::abs(off));
        if (said.empty()) {
            reed.pitch = hz(tone);
            reed.slides = 0.13;
            reed.blow(0.54);
        }
        const bool quick = said.size() > 12 && said[said.size() - 12] != said.back();
        const bool lands = quick && said.back() != tone;
        if (lands) {
            reed.go(hz(tone), true);
        } else if (!quick) {
            reed.quick = 0.0;
            reed.toward = hz(lean);
        }
        said.push_back(tone);
    }

    /** @brief What you said is the phrase from now on. If it was quiet, a new evening begins. */
    void take()
    {
        players.reed.blow(0.0);
        Line heard;
        for (const double tone : said) {
            if (heard.empty() || heard.back().pitch != tone) {
                heard.push_back({ tone, 0.0 });
            }
            heard.back().beats += 0.01;
        }
        said.clear();
        std::erase_if(heard, [](const Note& note) { return note.beats < 0.07; });
        if (heard.size() < 2) {
            return;
        }
        heard.erase(heard.begin(), heard.end() - std::min<size_t>(7, heard.size()));
        fit(heard);
        phrase = heard;
        if (part == Part::Quiet || part == Part::Finding) {
            begin();
        }
    }

    /** @brief Into four beats, by halves, with one for the last. */
    void fit(Line& line) const
    {
        const double all = length(line) - line.back().beats;
        line.back().beats = 1.0;
        double left = 3.0;
        for (size_t i = 0; i + 1 < line.size(); ++i) {
            const double rest = 0.5 * (line.size() - 2 - i);
            const double wish = std::round(6.0 * line[i].beats / all) / 2.0;
            line[i].beats = std::clamp(wish, 0.5, std::max(0.5, left - rest));
            left -= line[i].beats;
        }
        line.front().beats += std::max(0.0, left);
    }

    /** @brief A hundred times a second. */
    void go_on()
    {
        if (held) {
            lend();
        } else if (!said.empty()) {
            take();
        }
        beat += 0.004 * (wants - beat);
        place += 0.01 / beat;
        while (planned < place + 2.0) {
            think();
        }
        while (!due.empty() && due.begin()->first <= place + 0.011 / beat) {
            const auto now = due.extract(due.begin());
            now.mapped()(std::max(0.0, (now.key() - place) * beat * 48000.0));
        }
        if (std::abs(pulls - pull) > 1e-4) {
            pull += 0.12 * (pulls - pull);
        }
        for (auto* string : players.pulled) {
            if (std::abs(string->tuned - hz(pull)) > 0.05) {
                string->tune(hz(pull));
            }
        }
        const double low = hz(drone - 1.0);
        if (std::abs(players.drone[0]->tuned - low) > 0.05) {
            players.drone[0]->tune(std::lerp(players.drone[0]->tuned, low, 0.02), 12.0);
        }
        skins.go_on();
    }
};
