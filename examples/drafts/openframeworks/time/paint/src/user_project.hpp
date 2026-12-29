#pragma once

#include "picture.hpp"

#include "MayaFlux/Kinesis/Discrete/Transform.hpp"

/** @brief What the ear of the program is like. Times are in seconds. */
constexpr struct {
    double your_turn { 8.0 }; ///< it listens to you
    double alone { 16.0 }; ///< without a hand until it paints by itself
    float step { 1.0F / 60.0F };
} touch;

void settings()
{
    auto& input = Config::get_global_stream_info().input;
    input.enabled = true;
    input.channels = 1;
}

/** @brief The painting, whoever reads it, and what it is painted with. */
struct Studio {
    Readers on;
    Hand hand { on };
    std::list<Words> said; ///< the ones before are kept, since somebody may still be saying them
    std::vector<double> right;
    std::shared_ptr<Kakshya::DynamicSoundStream> yours;
    std::shared_ptr<Kriya::BufferPipeline> recorder;
    bool listens {};
    double quiet { touch.alone };

    void open()
    {
        auto left = vega.AudioBuffer() | Audio[0];
        attach_quick_process(
            [this](const std::shared_ptr<Buffers::AudioBuffer>& ear) {
                on.speak(ear->get_data(), right);
            },
            left);
        auto other = vega.AudioBuffer() | Audio[1];
        attach_quick_process(
            [this](const std::shared_ptr<Buffers::AudioBuffer>& ear) {
                std::ranges::copy(right, ear->get_data().begin());
            },
            other);
    }

    /** @brief Whoever touches it has it, and then all of them read. */
    void yours_now()
    {
        if (quiet >= touch.alone) {
            hand.stops();
            std::ranges::fill(on.sings, true);
            on.rests = 1.6;
        }
        quiet = 0.0;
    }

    /** @brief Paints with somebody else. If nobody says anything in it, this one stays. */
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
        hand.stops();
        for (int who = 0; who < painting.voices; ++who) {
            cancel_task(std::format("voice {}", who));
        }
        said.push_back(std::move(words));
        schedule_task("begins", begins(said.back()), true);
    }

    /** @brief Hands them the new words between two blocks, when nobody says the old ones. */
    Vruta::SoundRoutine begins(const Words& words)
    {
        co_await Kriya::GetAudioPromise {};
        co_await wait(0.03);
        for (auto& throat : on.throats) {
            throat.say({});
        }
        co_await wait(1.0);
        on.takes(words);
        for (int who = 0; who < painting.voices; ++who) {
            schedule_task(std::format("voice {}", who), reads(on, who), true);
        }
    }

    void listen()
    {
        if (listens) {
            return;
        }
        listens = true;
        std::ranges::fill(on.sings, false);
        yours = create_ring(touch.your_turn);
        recorder = record(yours, 0, touch.your_turn).first;
        const auto paints_it = [this] {
            listens = false;
            std::ranges::fill(on.sings, true);
            takes(yours->snapshot(seconds_to_samples(touch.your_turn)));
        };
        schedule_sequence({ { touch.your_turn + 0.2, paints_it } }, "you",
            Vruta::ProcessingToken::FRAME_ACCURATE);
    }
};

/**
 * @brief Paint.
 *
 * Five people read, each along a brushstroke of their own. Press on somebody and drag, and you
 * paint with their words: each is said under your hand for as long as you stay on it. From then on
 * they have to go where you put it to say it. Paint over others and they are taken along.
 *
 * The other button rubs words out, and they go back. Space listens to you for eight seconds, and
 * then you are the paint. O opens a recording.
 */
void compose()
{
    auto window = create_window({ .title = "Paint", .width = 1280, .height = 720 });
    window->show();

    auto& studio = make_persistent<Studio>();
    auto& picture = make_persistent<Picture>(window);
    studio.open();
    const auto poem = Config::project_root() + "/data/sound/because_i_could_not_stop.wav";
    studio.takes(vega.read_audio(poem));

    const auto place = [window](double x, double y) {
        const auto at = normalize_coords(x, y, window);
        return glm::vec2(at.x * aspect_ratio(window), at.y);
    };
    on_mouse_drag(
        window, IO::MouseButtons::Left,
        [&studio, place](double x, double y) { studio.hand.move(place(x, y)); },
        [&studio, place](double x, double y) {
            studio.yours_now();
            studio.hand.press(place(x, y));
        },
        [&studio](double, double) { studio.hand.release(); });
    on_mouse_drag(
        window, IO::MouseButtons::Right,
        [&studio, place](double x, double y) { studio.hand.rub(place(x, y)); },
        [&studio, place](double x, double y) {
            studio.yours_now();
            studio.hand.rub(place(x, y));
        },
        nullptr);
    on_key_pressed(window, IO::Keys::Space, [&studio] {
        studio.yours_now();
        studio.listen();
    });
    on_key_pressed(window, IO::Keys::O, [&studio] { studio.takes(vega.read_audio()); });

    auto& score = make_persistent<Kriya::EventChain>(
        get_scheduler(), "score", Vruta::ProcessingToken::FRAME_ACCURATE);
    write_score(score, studio.hand);
    score.forever();

    schedule_metro(
        touch.step,
        [&] {
            studio.hand.moment(touch.step);
            picture.show(studio.hand, touch.step);
            const bool busy = studio.listens || (studio.hand.down && !studio.hand.makes);
            studio.quiet = busy ? 0.0 : studio.quiet + touch.step;
            if (studio.quiet < touch.alone && score.is_active()) {
                score.cancel();
            } else if (studio.quiet >= touch.alone && !score.is_active()
                && studio.on.canvas.words) {
                score.start();
            }
        },
        "picture", Vruta::ProcessingToken::FRAME_ACCURATE);
}
