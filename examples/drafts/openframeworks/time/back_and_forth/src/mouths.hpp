#pragma once

#include "count.hpp"

/** The spoken numbers, and where in them each voice is. */
struct Mouths {
    /** What somebody was last told to say, and at which sample of the coming block. */
    struct Call {
        int number { crowd.numbers }, times {};
        size_t offset {};
    };

    /** One reading of a word. The one before it fades out under it when it is cut off. */
    struct Reading {
        double at {};
        size_t end {}, fades {};
    };
    struct Ear {
        std::array<Reading, crowd.voices> now {}, before {};
        std::array<int, crowd.voices> heard {};
    };

    std::array<std::vector<double>, crowd.voices> words;
    std::array<Call, crowd.voices> calls;
    std::array<Ear, 2> ears;
    std::array<std::atomic<double>, crowd.voices> loud {};
    std::array<std::atomic<double>, crowd.voices> hiss {}; ///< high in an s, low in an o
    std::array<std::atomic<double>, crowd.voices> speed {}; ///< a drawn out word is slower, and so deeper
    size_t slot {}, fade {}; ///< samples kept for a word, and for its end when it is cut

    void open()
    {
        std::ranges::for_each(speed, [](auto& own) { own = 1.0; });
        const auto folder = std::filesystem::path(Config::project_root()) / "data/voices";
        for (int i = 0; i < crowd.voices; ++i) {
            const auto file = folder / std::format("{}.wav", i);
            const auto stream = get_io_manager()->load_audio_bounded(file.string(), 12 * 48000);
            slot = stream->get_sample_rate(); // each word has a second of its own
            fade = slot / 110;
            words[i].resize(11 * slot);
            stream->get_channel_frames(words[i], 0, 0);
        }
        for (uint32_t side = 0; side < 2; ++side) {
            auto buffer = vega.AudioBuffer() | Audio[side];
            attach_quick_process([this, side](const std::shared_ptr<Buffers::AudioBuffer>& out) {
                fill(out->get_data(), side);
            },
                buffer);
        }
    }

    void say(int who, int number)
    {
        const auto now = get_scheduler()->current_units(Vruta::ProcessingToken::SAMPLE_ACCURATE);
        calls[who] = { number, calls[who].times + 1, now % Config::get_buffer_size() };
    }

private:
    double read(int who, Reading& reading, double pace)
    {
        if (reading.at + 1.0 >= reading.end) {
            return 0.0;
        }
        const size_t whole = reading.at;
        const double sample = std::lerp(words[who][whole], words[who][whole + 1], reading.at - whole);
        reading.at += pace;
        if (reading.fades == 0) {
            return sample;
        }
        const double left = reading.end - reading.at;
        return sample * left / reading.fades;
    }

    void fill(std::span<double> out, uint32_t side)
    {
        auto& ear = ears[side];
        std::ranges::fill(out, 0.0);
        for (int who = 0; who < crowd.voices; ++who) {
            const Call call = calls[who];
            const bool called = ear.heard[who] != call.times;
            ear.heard[who] = call.times;
            const double right = (who + 0.5) / crowd.voices;
            const double pan = 1.4 * std::sqrt(side == 0 ? 1.0 - 0.8 * right : 0.2 + 0.8 * right);
            auto& now = ear.now[who];
            const double pace = speed[who];
            double sum = 0.0, rough = 0.0, last = 0.0;
            for (size_t n = 0; n < out.size(); ++n) {
                if (called && n == call.offset) {
                    ear.before[who] = { now.at, std::min<size_t>(now.at + fade, now.end), fade };
                    const size_t start = call.number * slot;
                    now = { 1.0 * start, call.number < crowd.numbers ? start + slot : start, 0 };
                }
                const double sample = read(who, now, pace) + read(who, ear.before[who], 1.0);
                out[n] += pan * sample;
                sum += sample * sample;
                rough += (sample - last) * (sample - last);
                last = sample;
            }
            if (side == 0) {
                loud[who] = std::sqrt(sum / out.size());
                hiss[who] = std::min(rough / (sum + 1e-5), 1.0);
            }
        }
    }
};
