#pragma once

#include "picture.hpp"

#include "MayaFlux/Kinesis/Discrete/Transform.hpp"

/** @brief What the hand and the ear of the program are like. Times are in seconds. */
constexpr struct {
    double your_turn { 8.0 }; ///< it listens to you
    double soonest { 0.8 }; ///< they can meet, however near it is
    double each { 4.5 }; ///< for as much of the way as half the height of the picture
    double alone { 14.0 }; ///< without a hand until they go on by themselves
} touch;

void settings()
{
    auto& input = Config::get_global_stream_info().input;
    input.enabled = true;
    input.channels = 1;
}

/** @brief The five of them, what they say, and the hand. */
struct Place {
    Rendezvous on;
    std::list<Words> said; ///< the ones before are kept, since somebody may still be saying them
    std::vector<double> right;
    std::shared_ptr<Kakshya::DynamicSoundStream> yours;
    std::shared_ptr<Kriya::BufferPipeline> recorder;
    bool listens {};
    double quiet { touch.alone };
    int phrase {};

    void open()
    {
        on.live = [this](const Leg& leg) {
            schedule_task(std::format("leg {}", leg.number), lives(on.voices, leg), true);
        };
        on.stop = [this] { cancel_task(std::format("leg {}", on.number)); };

        auto left = vega.AudioBuffer() | Audio[0];
        attach_quick_process([this](const std::shared_ptr<Buffers::AudioBuffer>& ear) {
            on.voices.speak(ear->get_data(), right);
        },
            left);
        auto other = vega.AudioBuffer() | Audio[1];
        attach_quick_process([this](const std::shared_ptr<Buffers::AudioBuffer>& ear) {
            std::ranges::copy(right, ear->get_data().begin());
        },
            other);
    }

    /** @brief They will meet there. The further away it is, the longer they have. */
    void press(glm::vec2 where)
    {
        if (!on.words || listens) {
            return;
        }
        const auto from = on.legs.empty() ? glm::vec2(0.0F) : on.legs.back().asked.where;
        const double far = glm::distance(from, where);
        quiet = 0.0;
        on.voices.held = true;
        const double seconds = touch.soonest + touch.each * far;
        on.meet({ .where = where, .seconds = seconds, .phrase = ++phrase });
    }

    /** @brief Gives them something else to say, unless nobody says anything in it. */
    void takes(const std::shared_ptr<Kakshya::SoundStreamContainer>& recording)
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
        on.stop();
        said.push_back(std::move(words));
        schedule_task("begins", begins(said.back()), true);
    }

    /** @brief Hands them the new words between two blocks, when nobody says the old ones. */
    Vruta::SoundRoutine begins(const Words& words)
    {
        co_await Kriya::GetAudioPromise {};
        for (auto& throat : on.voices.throats) {
            throat.say({});
        }
        co_await wait(1.0);
        on.takes(words);
        on.voices.done = on.number;
        phrase = 0;
    }

    void listen()
    {
        if (listens) {
            return;
        }
        listens = true;
        on.stop();
        on.voices.done = on.number;
        for (auto& throat : on.voices.throats) {
            throat.say({});
        }
        yours = create_ring(touch.your_turn);
        recorder = record(yours, 0, touch.your_turn).first;
        const auto says_it = [this] {
            listens = false;
            takes(yours->snapshot(seconds_to_samples(touch.your_turn)));
        };
        schedule_sequence({ { touch.your_turn + 0.2, says_it } }, "you",
            Vruta::ProcessingToken::FRAME_ACCURATE);
    }
};

/**
 * @brief When do they meet?
 *
 * Five people wander through one recording, each at their own pace. Press anywhere, and that is
 * where all of them will say the same word at the same time. The further away it is, the longer
 * they have. Keep the button down, and they stay on the last word until you let go. Press somewhere
 * else before they are there, and all of them find another way.
 *
 * Space listens to you for eight seconds, and then that is what they say. O opens a recording.
 */
void compose()
{
    auto window = create_window({ .title = "When do they meet?", .width = 1280, .height = 720 });
    window->show();

    auto& here = make_persistent<Place>();
    auto& picture = make_persistent<Picture>(window);
    here.open();
    const auto poem = Config::project_root() + "/data/sound/because_i_could_not_stop.wav";
    here.takes(vega.read_audio(poem));

    const auto place = [window](double x, double y) {
        const auto at = normalize_coords(x, y, window);
        return glm::vec2(at.x * aspect_ratio(window), at.y);
    };
    on_mouse_pressed(window, IO::MouseButtons::Left,
        [&here, place](double x, double y) { here.press(place(x, y)); });
    on_mouse_released(window, IO::MouseButtons::Left,
        [&here](double, double) { here.on.voices.held = false; });
    on_key_pressed(window, IO::Keys::Space, [&here] { here.quiet = 0.0; here.listen(); });
    on_key_pressed(window, IO::Keys::O, [&here] { here.takes(vega.read_audio()); });

    auto& score = make_persistent<Kriya::EventChain>(get_scheduler(), "score",
        Vruta::ProcessingToken::FRAME_ACCURATE);
    write_score(score, here.on);
    score.forever();

    schedule_metro(
        ropes.step, [&] {
            picture.show(here.on);
            // Whoever has pressed has it, until it has been quiet for a while.
            const bool goes = here.listens || (here.quiet < touch.alone && !here.on.done());
            here.quiet = goes ? 0.0 : here.quiet + ropes.step;
            if (here.quiet < touch.alone && score.is_active()) {
                score.cancel();
            } else if (here.quiet >= touch.alone && !score.is_active() && here.on.words) {
                score.start();
            }
        },
        "picture", Vruta::ProcessingToken::FRAME_ACCURATE);
}
