#pragma once

#include "ragas.hpp"

/** @brief A tone, in octaves above home, and how many beats it is held. Or nobody, as long. */
struct Note {
    double pitch, beats;
    bool rests = false;
};

using Line = std::vector<Note>;

double length(const Line& line)
{
    const auto longer = [](double sum, const Note& note) { return sum + note.beats; };
    return std::accumulate(line.begin(), line.end(), 0.0, longer);
}

/** @brief What can become of a phrase. It is never turned into anything that is not made of it. */
struct Turns {
    std::vector<double> ladder; ///< Every tone there is now, from low to high

    size_t rung(double pitch) const
    {
        const auto far = [pitch](double other) { return std::abs(other - pitch); };
        return std::ranges::min_element(ladder, {}, far) - ladder.begin();
    }

    double step(double pitch, int by) const
    {
        return ladder[std::clamp<int>(rung(pitch) + by, 0, ladder.size() - 1)];
    }

    /** @brief The last few tones of it, without what is said twice in a row. */
    Line tail(const Line& line, size_t count) const
    {
        Line found;
        for (const auto& note : line) {
            if (found.empty() || rung(found.back().pitch) != rung(note.pitch)) {
                found.push_back(note);
            }
        }
        found.erase(found.begin(), found.end() - std::min(count, found.size()));
        return found;
    }

    /**
     * @brief The same length, and turned a little further with each time.
     * @param least The shortest a tone may be, in beats
     */
    Line turn(Line line, int times, double least) const
    {
        for (int i = 0; i < times && line.size() > 2; ++i) {
            const size_t last = line.size() - 1; // where it lands is left alone
            const size_t at = get_uniform_random(0.0, last - 0.01);
            const double kind = get_uniform_random(0.0, 1.0);
            const bool long_enough = line[at].beats >= 2.0 * least;
            if (kind < 0.25 && long_enough) { // struck twice
                line[at].beats /= 2.0;
                line.insert(line.begin() + at, line[at]);
            } else if (kind < 0.5 && long_enough) { // by way of a neighbour
                line[at].beats /= 2.0;
                const int to = line[at + 1].pitch > line[at].pitch ? -1 : 1;
                line.insert(line.begin() + at + 1, { step(line[at].pitch, to), line[at].beats });
            } else if (kind < 0.8 && at + 1 < last) { // it dwells on one, and leaves the next out
                line[at].beats += line[at + 1].beats;
                line.erase(line.begin() + at + 1);
            } else { // a part of it is lifted
                for (size_t k = at; k < std::min(at + 2, last); ++k) {
                    line[k].pitch = step(line[k].pitch, 1);
                }
            }
        }
        return walk(line);
    }

    /** @brief Nobody leaps further than a hand can reach without looking. */
    Line walk(Line line) const
    {
        for (size_t i = 1; i + 1 < line.size(); ++i) {
            const int off = int(rung(line[i].pitch)) - int(rung(line[i - 1].pitch));
            if (std::abs(off) > 2) {
                line[i].pitch = step(line[i - 1].pitch, off > 0 ? 2 : -2);
            }
        }
        return line;
    }

    /** @brief It rests on a strong tone that is near, and not on home, and so it is not over. */
    Line open(Line line) const
    {
        const double from = line[line.size() - 2].pitch;
        const std::array rests { step(-0.415, 0), step(0.415, 0), step(0.585, 0), 1.0 };
        const auto far = [from](double tone) {
            const double way = std::abs(tone - from);
            return way < 0.01 ? 0.4 : way;
        };
        line.back().pitch = *std::ranges::min_element(rests, {}, far);
        return line;
    }

    /** @brief The beginning of it, carried up a step at a time, and held where it gets to. */
    Line climb(const Line& line, double beats) const
    {
        Line start;
        for (const auto& note : line) {
            if (length(start) < 1.9) {
                start.push_back(note);
            }
        }
        Line all;
        int up = -1;
        while (length(all) + length(start) <= beats - 1.9) {
            for (auto note : start) {
                note.pitch = step(note.pitch, up);
                all.push_back(note);
            }
            ++up;
        }
        const double held = beats - length(all) - 1.0;
        all.push_back({ step(all.back().pitch, 1), held });
        all.push_back({ 0.0, 1.0, true });
        return walk(all);
    }

    /** @brief A longer thought: it says it, stops, and says it another way. */
    Line speak(const Line& line, double beats, int times, double least) const
    {
        Line all;
        while (length(all) + length(line) <= beats + 0.01) {
            Line next = turn(line, times, least);
            const double room = beats - length(all) - length(next);
            if (room > 0.01) {
                next = open(next);
                next.back().beats += 0.5 * std::min(room, 2.0);
                next.push_back({ 0.0, 0.5 * std::min(room, 2.0), true });
            }
            all.insert(all.end(), next.begin(), next.end());
        }
        if (beats - length(all) > 0.01) {
            all.push_back({ 0.0, beats - length(all), true });
        }
        return all;
    }

    /** @brief On to the nearest tones there are now. */
    Line settle(Line line) const
    {
        for (auto& note : line) {
            note.pitch = step(note.pitch, 0);
        }
        return line;
    }
};
