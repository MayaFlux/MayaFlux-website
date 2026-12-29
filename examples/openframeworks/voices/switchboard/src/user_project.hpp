#pragma once

#include "picture.hpp"
#include "score.hpp"

/** @brief What the hand and the ear of the program are like. */
constexpr struct {
    double your_turn { 8.0 }; ///< seconds it listens to you
    double alone { 20.0 }; ///< seconds without a hand until they go on by themselves
    float near { 0.09F }; ///< how near to a thread the hand has to be to take hold of it
    float pull { 0.30F }; ///< how far it is pulled until it gives way
} touch;

void settings()
{
    auto& input = Config::get_global_stream_info().input;
    input.enabled = true;
    input.channels = 1;
}

/** @brief The board with its lines plugged in, what is said on them, and the hand on it. */
struct Switchboard {
    Board on;
    Hand hand;
    std::list<Words> said; ///< the ones before are kept, since somebody may still be saying them
    std::shared_ptr<Kakshya::DynamicSoundStream> yours;
    std::shared_ptr<Kriya::BufferPipeline> recorder;
    Kriya::Timer until { get_scheduler(), Vruta::ProcessingToken::FRAME_ACCURATE };
    bool listens {};
    double quiet { touch.alone };

    [[nodiscard]] std::string name(int call) const
    {
        return std::format("call {}", on.calls[call].number);
    }

    void open()
    {
        on.connect = [this](int call) {
            schedule_task(name(call), talk(Seat { on, call }), true);
        };
        on.cut = [this](int call) { cancel_task(name(call)); };

        on.people.air.open();
    }

    /** @brief Gives them something else to say, unless nobody says anything in it. */
    void takes(const std::shared_ptr<Kakshya::SoundStreamContainer>& recording)
    {
        if (!recording) {
            return;
        }
        Words words(voice_of(*recording), Config::get_sample_rate());
        if (words.phrases.empty()) {
            return;
        }
        cut_all(on);
        said.push_back(std::move(words));
        schedule_task("begins", begins(said.back()), true);
    }

    /** @brief Hands them the new words between two blocks, when nobody says the old ones. */
    Vruta::SoundRoutine begins(const Words& words)
    {
        co_await Kriya::GetAudioPromise {};
        while (on.busy() > 0) {
            co_await wait(0.01);
        }
        co_await wait(0.3);
        on.words = &words;
        on.forgets();
        on.people.air.takes(words);
    }

    void listen()
    {
        if (listens) {
            return;
        }
        listens = true;
        cut_all(on);
        yours = create_ring(touch.your_turn);
        recorder = record(yours, 0, touch.your_turn).first;
        const auto says_it = [this] {
            listens = false;
            takes(yours->snapshot(seconds_to_samples(touch.your_turn)));
        };
        until.schedule(touch.your_turn + 0.2, says_it);
    }

    [[nodiscard]] int person_at(glm::vec2 at) const
    {
        const auto near = [at](const Person& person) {
            return glm::distance(at, person.home) / person.size;
        };
        const auto nearest = std::ranges::min_element(room.all, {}, near);
        return near(*nearest) < 1.0F ? std::ranges::distance(room.all.begin(), nearest) : -1;
    }

    [[nodiscard]] int call_at(glm::vec2 at) const
    {
        for (int which = 0; which < manners.calls; ++which) {
            const auto& call = on.calls[which];
            const auto from = room.all[call.from].home, way = room.all[call.to].home - from;
            const float part = glm::dot(at - from, way) / glm::dot(way, way);
            const float along = glm::clamp(part, 0.15F, 0.85F);
            if (call.taken && glm::distance(at, from + way * along) < touch.near) {
                return which;
            }
        }
        return -1;
    }

    void press(glm::vec2 at)
    {
        quiet = 0.0;
        const int call = call_at(at);
        hand = { .from = call < 0 ? person_at(at) : -1, .holds = call, .at = at, .began = at };
    }

    void move(glm::vec2 at)
    {
        quiet = 0.0;
        hand.at = at;
        if (hand.holds >= 0 && glm::distance(at, hand.began) > touch.pull) {
            on.cut(hand.holds);
            hand.holds = -1;
        }
    }

    void release()
    {
        const int to = person_at(hand.at);
        if (hand.from >= 0 && to >= 0 && to != hand.from && call_between(on, hand.from, to) < 0) {
            dial(on, hand.from, to);
        }
        hand = {};
    }
};

/**
 * @brief The switchboard.
 *
 * Five people have one recording between them. Drag from one to another and they are connected:
 * the first begins a sentence, and if the other answers they finish it. Take hold of a thread and
 * pull, and they are cut off, in the middle of a word or not. Connect them again and they go on.
 *
 * Space listens to you for eight seconds, and then that is what they say. O opens a recording, and
 * C cuts everybody off. Left alone, they call each other.
 */
void compose()
{
    auto window = create_window({ .title = "The switchboard", .width = 1280, .height = 720 });
    window->show();

    auto& office = make_persistent<Switchboard>();
    auto& picture = make_persistent<Picture>(window);
    office.open();
    const auto poem = Config::project_root() + "/data/sound/because_i_could_not_stop.wav";
    office.takes(vega.read_audio(poem));

    const auto place = [window](double x, double y) {
        return glm::vec2(normalize_coords_aspect(x, y, window));
    };
    on_mouse_drag(
        window, IO::MouseButtons::Left,
        [&office, place](double x, double y) { office.move(place(x, y)); },
        [&office, place](double x, double y) { office.press(place(x, y)); },
        [&office](double, double) { office.release(); });
    on_key_pressed(window, IO::Keys::Space, [&office] { office.listen(); });
    on_key_pressed(window, IO::Keys::O, [&office] { office.takes(vega.read_audio()); });
    on_key_pressed(window, IO::Keys::C, [&office] { office.quiet = 0.0; cut_all(office.on); });

    auto& score = make_persistent<Kriya::EventChain>(get_scheduler(), "score");
    write_score(score, office.on);
    score.forever();

    schedule_metro(
        cloth.step, [&] {
            picture.show(office.on, office.hand);
            // Whoever touches the board has it, until it has been quiet for a while.
            const bool calls = office.quiet < touch.alone && office.on.busy() > 0;
            const bool waits = office.listens || calls;
            office.quiet = waits ? std::min(office.quiet, 0.0) : office.quiet + cloth.step;
            if (office.quiet < touch.alone && score.is_active()) {
                score.cancel();
            } else if (office.quiet >= touch.alone && !score.is_active() && office.on.words) {
                score.start();
            }
        },
        "picture", Vruta::ProcessingToken::FRAME_ACCURATE);
}
