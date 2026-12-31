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
    std::array<std::atomic<float>, 6> rings {}; ///< for the eye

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
        rings[which] = 1.0F;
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
    std::atomic<float> gong_rings {};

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
        gong_rings = 1.0F;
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

/** @brief A dot for each key, and a large one for the gong. What rings is bright. */
struct Picture {
    std::shared_ptr<Nodes::GpuSync::PointCollectionNode> dots = vega.PointCollectionNode();

    explicit Picture(std::shared_ptr<Core::Window> window)
    {
        for (int i = 0; i < 25; ++i) {
            dots->add_point({ .size = 1.0F });
        }
        auto drawn = vega.GeometryBuffer(dots | Graphics) | Graphics;
        drawn->setup_rendering({ .target_window = window });
    }

    void dot(size_t which, glm::vec3 place, float size, float bright)
    {
        const glm::vec4 bronze(1.0F, 0.62F, 0.24F, 1.0F);
        dots->update_point(which, { .position = place, .color = bright * bronze, .size = size });
    }

    void show(Gamelan& gamelan)
    {
        const std::array heights { -0.1F, -0.45F, -0.78F, 0.2F };
        const std::array sizes { 44.0F, 58.0F, 50.0F, 24.0F };
        for (size_t r = 0; auto* row : gamelan.rows) {
            const float waits = row->called ? 0.14F : 0.04F;
            for (size_t key = 0; key < row->keys.size(); ++key) {
                const float ring = 0.975F * row->rings[key];
                row->rings[key] = ring;
                dot(6 * r + key, { 0.2F * key - 0.5F, heights[r], 0.0F },
                    sizes[r] * (1.0F + 0.18F * ring), std::lerp(waits, 1.0F, ring));
            }
            ++r;
        }
        const float ring = 0.993F * gamelan.gong_rings;
        gamelan.gong_rings = ring;
        dot(24, { 0.0F, 0.62F, 0.0F }, 150.0F, std::lerp(0.1F, 1.0F, ring));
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
 * @brief The same again, and now you see who plays, and what is still ringing.
 *
 * 1 2 3 4 call a row or send it away. Up is quicker and Down slower. Space makes the next time
 * round the last. A S D F G H are the middle row, for you.
 */
void compose()
{
    auto window = create_window({ .title = "To the gong", .width = 1280, .height = 720 });
    window->show();

    auto& gamelan = make_persistent<Gamelan>();
    listen(window, gamelan);

    auto& picture = make_persistent<Picture>(window);
    schedule_metro(1.0 / 60.0, [&] { picture.show(gamelan); }, "picture",
        Vruta::ProcessingToken::FRAME_ACCURATE);
}
