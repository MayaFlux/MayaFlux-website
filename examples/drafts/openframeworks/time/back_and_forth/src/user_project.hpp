#pragma once

#include "picture.hpp"

/** @brief What the hand and the ear of the program are like. */
constexpr struct {
    double your_turn { 8.0 }; ///< seconds it listens to you
    float reach { 0.38F }; ///< how much of the sheet the hand takes along
    float grip { 46.0F };
} touch;

void settings()
{
    auto& input = Config::get_global_stream_info().input;
    input.enabled = true;
    input.channels = 1;
}

/** @brief The sheet with the voices on it, and the hand. */
struct Room {
    Table on;
    Ear ear;
    std::array<int, circle.count> numbers {}; ///< of what each of them is reading
    int number {};
    std::list<Words> read; ///< the ones before are kept, since somebody may still be saying them
    std::shared_ptr<Kakshya::DynamicSoundStream> yours;
    std::shared_ptr<Kriya::BufferPipeline> recorder;
    Kriya::Timer until { get_scheduler(), Vruta::ProcessingToken::FRAME_ACCURATE };
    bool listens {}, holds {};
    glm::vec2 hand {}, goes {};

    void open()
    {
        on.read = [this](int who, int phrase, int many) {
            on.stop(who);
            numbers[who] = ++number;
            schedule_task(std::format("reader {}", number),
                reads(Turn { on.readers, who }, *on.words, phrase, many), true);
        };
        on.stop = [this](int who) { cancel_task(std::format("reader {}", numbers[who])); };

        on.readers.air.open();
    }

    /** @brief One moment of all of it. */
    void moment()
    {
        if (holds) {
            on.sheet.push(hand, touch.reach, [this](glm::vec2) { return touch.grip * goes; });
        }
        goes *= 0.6F;
        on.moment();
        ear.hear(on.readers);
    }

    void drag(glm::vec2 to)
    {
        goes += to - hand;
        hand = to;
    }

    void stop_all()
    {
        for (int who = 0; who < circle.count; ++who) {
            on.stop(who);
        }
    }

    /** @brief Gives them something else to read. If nobody says anything in it, they read on. */
    void takes(const std::shared_ptr<Kakshya::SoundStreamContainer>& recording, auto&& then)
    {
        if (!recording) {
            return;
        }
        Words words(voice_of(*recording), Config::get_sample_rate());
        if (words.phrases.empty()) {
            if (on.words) {
                then();
            }
            return;
        }
        stop_all();
        read.push_back(std::move(words));
        schedule_task("begins", begins(read.back(), then), true);
    }

    /** @brief Hands them the new words between two blocks, when nobody says the old ones. */
    Vruta::SoundRoutine begins(const Words& words, std::function<void()> then)
    {
        co_await Kriya::GetAudioPromise {};
        co_await wait(0.4);
        on.words = &words;
        on.readers.held = false;
        on.readers.air.takes(words);
        then();
    }

    void listen(auto&& then)
    {
        if (listens) {
            return;
        }
        listens = true;
        yours = create_ring(touch.your_turn);
        recorder = record(yours, 0, touch.your_turn).first;
        const auto reads_it = [this, then] {
            listens = false;
            takes(yours->snapshot(seconds_to_samples(touch.your_turn)), then);
        };
        until.schedule(touch.your_turn + 0.2, reads_it);
    }
};

/**
 * @brief Back and forth.
 *
 * Five people read from a sheet that they are lying on. What they sing folds it, and the folds
 * decide how they can read on. Take hold of the sheet and drag it: whoever is there is taken along
 * and has to live with it.
 *
 * Space listens to you for eight seconds and then that is what they read. O opens a recording.
 */
void compose()
{
    auto window = create_window({ .title = "Back and forth", .width = 1280, .height = 720 });
    window->show();

    auto& here = make_persistent<Room>();
    auto& picture = make_persistent<Picture>(window);
    auto& score = make_persistent<Kriya::EventChain>(get_scheduler(), "score");
    here.open();
    write_score(score, here.on);
    score.forever();
    const auto again = [&score] { score.start(); };
    const auto stops = [&here, &score] {
        score.cancel();
        here.stop_all();
        here.on.winds = 0.0F;
        here.on.readers.held = false;
    };
    const auto poem = Config::project_root() + "/data/sound/because_i_could_not_stop.wav";
    here.takes(vega.read_audio(poem), again);

    schedule_metro(
        linen.step, [&] {
            here.moment();
            picture.show(here.ear, here.on);
        },
        "sheet", Vruta::ProcessingToken::FRAME_ACCURATE);

    const auto place = [window](double x, double y) {
        return glm::vec2(normalize_coords_aspect(x, y, window));
    };
    on_mouse_drag(
        window, IO::MouseButtons::Left,
        [&here, place](double x, double y) { here.drag(place(x, y)); },
        [&here, place](double x, double y) { here.hand = place(x, y); here.holds = true; },
        [&here](double, double) { here.holds = false; });
    on_key_pressed(window, IO::Keys::Space, [&here, stops, again] {
        stops();
        here.listen(again);
    });
    on_key_pressed(window, IO::Keys::O, [&here, stops, again] {
        if (const auto recording = vega.read_audio()) {
            stops();
            here.takes(recording, again);
        }
    });
}
