#pragma once

#include "picture.hpp"
#include "song.hpp"

#include "MayaFlux/Kinesis/Discrete/Transform.hpp"

/** @brief How long it listens to you, in seconds. */
constexpr double your_turn { 8.0 };

void settings()
{
    auto& input = Config::get_global_stream_info().input;
    input.enabled = true;
    input.channels = 1;
}

/** @brief The choir, and whatever it is singing. */
struct Piece {
    Choir choir;
    std::list<Words> sung; ///< the ones before are kept, since a vowel may still sound
    std::vector<double> right;
    std::shared_ptr<Kakshya::DynamicSoundStream> yours;
    std::shared_ptr<Kriya::BufferPipeline> recorder;
    bool listens {};

    void open()
    {
        auto left = vega.AudioBuffer() | Audio[0];
        attach_quick_process([this](const std::shared_ptr<Buffers::AudioBuffer>& ear) {
            choir.sing(ear->get_data(), right);
        },
            left);
        auto other = vega.AudioBuffer() | Audio[1];
        attach_quick_process([this](const std::shared_ptr<Buffers::AudioBuffer>& ear) {
            std::ranges::copy(right, ear->get_data().begin());
        },
            other);
    }

    /** @brief Sings a recording from its beginning, unless nobody says anything in it. */
    void sing(const std::shared_ptr<Kakshya::SoundStreamContainer>& recording)
    {
        if (!recording) {
            return;
        }
        const size_t length = recording->get_num_frames();
        const size_t channels = recording->get_num_channels();
        std::vector<double> all(length * channels), voice(length);
        recording->get_frames(std::span(all), 0, length);
        for (size_t i = 0; i < length; ++i) {
            voice[i] = all[i * channels];
        }
        const auto [least, most] = std::ranges::minmax(voice);
        Discrete::linear(voice, 0.7 / std::max({ -least, most, 0.02 }), 0.0);

        Words words(std::move(voice), Config::get_sample_rate());
        if (words.phrases.empty()) {
            return;
        }
        for (int me = 0; me < room.singers; ++me) {
            cancel_task(std::format("singer {}", me));
        }
        sung.push_back(std::move(words));
        schedule_task("begins", begins(sung.back()), true);
    }

    /** @brief Hands them the new words between two blocks, when nobody sings the old ones. */
    Vruta::SoundRoutine begins(const Words& words)
    {
        co_await Kriya::GetAudioPromise {};
        co_await wait(0.03);
        choir.hush();
        co_await wait(1.2);
        choir.takes(words);
        for (int me = 0; me < room.singers; ++me) {
            schedule_task(std::format("singer {}", me), sings(choir, me, words), true);
        }
    }

    void listen()
    {
        if (listens) {
            return;
        }
        listens = true;
        yours = create_ring(your_turn);
        recorder = record(yours, 0, your_turn).first;
        const auto sings_it = [this] {
            listens = false;
            sing(yours->snapshot(seconds_to_samples(your_turn)));
        };
        schedule_sequence({ { your_turn + 0.2, sings_it } }, "you",
            Vruta::ProcessingToken::FRAME_ACCURATE);
    }
};

/**
 * @brief A sentence, sung.
 *
 * Give it somebody talking, and five of them sing it. Hold the mouse and they hold what they sing.
 * Move up or down while you do, and the chord opens or closes. Let go, and they go on.
 *
 * Space listens to you for eight seconds and sings that. O opens a recording.
 */
void compose()
{
    auto window = create_window({ .title = "A sentence, sung", .width = 1280, .height = 720 });
    window->show();

    auto& piece = make_persistent<Piece>();
    auto& picture = make_persistent<Picture>(window);
    piece.open();
    const auto poem = Config::project_root() + "/data/sound/because_i_could_not_stop.wav";
    piece.sing(vega.read_audio(poem));

    schedule_metro(
        1.0 / strands.rate, [&] { picture.show(piece.choir, piece.listens); }, "picture",
        Vruta::ProcessingToken::FRAME_ACCURATE);

    auto& from = make_persistent(0.0);
    on_mouse_drag(
        window, IO::MouseButtons::Left,
        [&](double, double y) { piece.choir.opens = std::clamp((from - y) / 220.0, -1.0, 1.5); },
        [&](double, double y) {
            from = y;
            piece.choir.opens = 0.0;
            piece.choir.held = true;
        },
        [&](double, double) {
            piece.choir.opens = 0.0;
            piece.choir.held = false;
        });
    on_key_pressed(window, IO::Keys::Space, [&] { piece.listen(); });
    on_key_pressed(window, IO::Keys::O, [&] { piece.sing(vega.read_audio()); });
}
