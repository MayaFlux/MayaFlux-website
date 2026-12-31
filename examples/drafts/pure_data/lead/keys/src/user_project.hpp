#include "MayaFlux/MayaFlux.hpp"

void settings()
{
}

/** @brief Something struck. The higher a sound in it, the sooner it is gone. */
auto bronze(double pitch, std::vector<double> sounds, double seconds, double loud)
{
    auto body = vega.ModalNetwork(sounds, pitch, seconds) | Audio[{ 0, 1 }];
    for (size_t i = 0; i < sounds.size(); ++i) {
        body->set_mode_decay_time(i, seconds / std::pow(sounds[i], 1.7));
    }
    body->set({ .scale = loud });
    return body;
}

/** @brief A row of six keys, tuned to Kyahi Kanyut Mesem, a gamelan in Solo. */
struct Row {
    std::vector<std::shared_ptr<Nodes::Network::ModalNetwork>> keys;
    std::atomic<bool> called {}; ///< by you, and heard from after the next gong
    std::atomic<bool> plays {};

    Row(double octave, std::vector<double> sounds, double seconds, double loud)
    {
        for (const double pitch : { 250.0, 291.0, 331.0, 383.1, 439.1, 500.0 }) {
            keys.push_back(bronze(octave * pitch, sounds, seconds, loud));
        }
    }

    /** @brief One hand strikes, and the other stops what was still ringing. */
    void strike(size_t which)
    {
        for (auto& key : keys) {
            key->set({ .decay = 0.05 });
        }
        keys[which]->set({ .decay = 1.0 });
        keys[which]->excite(get_uniform_random(0.75, 1.0));
    }
};

/** @brief Four rows, a gong, and the line they all know. */
struct Gamelan {
    const std::vector<double> bar { 1.0, 2.34, 2.76, 4.75, 5.08, 5.91 };
    const std::vector<double> pot { 1.0, 1.52, 3.46, 3.92 };
    const std::vector<size_t> line { 0, 2, 1, 2, 0, 2, 1, 2, 3, 4, 3, 2, 1, 3, 2, 1 };

    Row middle { 1.0, bar, 2.8, 0.068 };
    Row low { 0.5, bar, 4.2, 0.042 };
    Row pots { 1.0, pot, 3.0, 0.05 };
    Row quick { 4.0, bar, 0.9, 0.032 };
    std::array<Row*, 4> rows { &middle, &low, &pots, &quick };
    std::shared_ptr<Nodes::Network::ModalNetwork> gong
        = bronze(62.5, { 1.0, 1.013, 1.48, 2.0, 2.021, 2.67, 3.02 }, 8.0, 0.065);

    std::atomic<double> pace { 0.5 }; ///< seconds from one note of the line to the next
    std::atomic<bool> ends {}; ///< the next time round is the last
    bool last {}; ///< this one is, and takes longer and longer

    [[nodiscard]] double wait(size_t note) const
    {
        return last && note > 9 ? pace * (1.0 + 0.35 * (note - 9)) : pace.load();
    }

    /** @brief At the gong, whoever was called comes in, and whoever was sent away goes. */
    void arrive()
    {
        gong->excite(1.0);
        for (auto* row : rows) {
            row->called = row->called && !last;
            row->plays = row->called.load();
        }
        if (last) {
            cancel_task("line");
        }
        last = !last && ends.exchange(false);
    }

    /** @brief The slower the line, the more there is to do between two notes of it. */
    void fill(size_t note)
    {
        size_t many = 1;
        while (wait(note) / many > 0.36) {
            many *= 2;
        }
        std::vector<size_t> between;
        for (size_t i = 0; i < many; ++i) {
            between.push_back(line[(note + i / 2 % 2) % line.size()]);
        }
        schedule_pattern(between, [this](size_t which) { quick.strike(which); },
            { wait(note) / many }, "fill");
    }

    void play(size_t note)
    {
        for (auto* row : { &middle, &low, &pots }) {
            if (row->plays && (row != &pots || note % 4 == 0)) {
                row->strike(line[note]);
            }
        }
        if (note == 0) {
            arrive();
        }
        if (quick.plays) {
            fill(note);
        }
    }

    /** @brief The line, round and round, as fast as you want it now. */
    void begin()
    {
        schedule_pattern([this](uint64_t step) { return step % line.size(); },
            [this](size_t note) { play(note); },
            [this](uint64_t step) { return std::vector { wait(step % line.size()) }; }, "line");
    }

    /** @brief Calls a row or sends it away. If nobody plays, this is where it starts. */
    void call(Row* row)
    {
        row->called = !row->called;
        if (std::ranges::none_of(rows, [](auto* other) { return other->plays.load(); })) {
            begin();
        }
    }
};

/** @brief Your keys, all of them asking and none of them interrupting. */
void listen(std::shared_ptr<Core::Window> window, Gamelan& gamelan)
{
    using IO::Keys;
    for (size_t i = 0; const auto key : { Keys::N1, Keys::N2, Keys::N3, Keys::N4 }) {
        on_key_pressed(window, key, [&gamelan, i] { gamelan.call(gamelan.rows[i]); });
        ++i;
    }
    for (size_t i = 0; const auto key : { Keys::A, Keys::S, Keys::D, Keys::F, Keys::G, Keys::H }) {
        on_key_pressed(window, key, [&gamelan, i] { gamelan.middle.strike(i); });
        ++i;
    }
    on_key_pressed(window, Keys::Up,
        [&gamelan] { gamelan.pace = std::max(gamelan.pace / 1.15, 0.28); });
    on_key_pressed(window, Keys::Down,
        [&gamelan] { gamelan.pace = std::min(gamelan.pace * 1.15, 2.4); });
    on_key_pressed(window, Keys::Space, [&gamelan] { gamelan.ends = true; });
}

/**
 * @brief The same line, and you decide what becomes of it. The window is for the keyboard.
 *
 * 1 2 3 4 call a row or send it away. Up is quicker and Down slower. Space makes the next time
 * round the last. A S D F G H are the middle row, for you.
 */
void compose()
{
    auto window = create_window({ .title = "To the gong", .width = 640, .height = 360 });
    window->show();

    auto& gamelan = make_persistent<Gamelan>();
    listen(window, gamelan);
}
