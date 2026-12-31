#include "sitar.hpp"
#include "threads.hpp"

void settings()
{
}

/** @brief Left is your breath, and you are the reed. Right moves a tone, or a phrase. */
struct Hand {
    std::atomic<bool> breathes {}, moves {}, clears {}, resets {}, turns {};
    std::atomic<bool> in_round {}, points {}; ///< What you are looking at, and if Shift is down
    std::atomic<int> times { 0 }; ///< Asked for, for the phrase you point at
    std::atomic<size_t> tone { 1 }, before { 1 }; ///< The one you are at, and the one you came from
    std::atomic<glm::vec2> at { glm::vec2(0.0F) };
};

/** @brief One step that somebody took. It has a place on the ground, and one in the round. */
struct Strand {
    Step step;
    glm::vec3 color;
    float hang, seconds; ///< and how long the light takes along it
    float age = 0.0F;
};

/**
 * @brief Two ways to see the same tones.
 *
 * On the ground they stand apart, and what you play is forgotten. In the round each is a strand
 * from sam to sam, and what you play is kept, there, to be said again every time.
 */
struct Weave {
    const glm::vec3 coral { 0.95F, 0.46F, 0.4F }, amber { 0.95F, 0.64F, 0.24F };
    const glm::vec3 pale { 1.0F, 0.88F, 0.74F };
    const std::array<glm::vec3, 4> kinds { glm::vec3(1.0F, 0.84F, 0.5F), { 0.55F, 0.9F, 0.85F },
        { 1.0F, 0.6F, 0.75F }, { 0.7F, 0.75F, 1.0F } };
    Threads threads;
    std::vector<Strand> strands;
    std::vector<float> lit = std::vector<float>(9);
    std::vector<bool> ticks = std::vector<bool>(ragas.size());
    Way way = Way::Either; ///< Which way your hand is taking a tone
    size_t heard = 0; ///< Steps of the sitar that have a strand
    float view = 0.0F, slack = 1.0F; ///< 0 is the ground, 1 is the round
    Phrase draft; ///< What you are drawing now
    std::map<double, size_t> struck; ///< With Shift, the tones you have put, by matras since sam
    double putting = -1.0; ///< The one that is still under your hand
    bool drawing = false;
    std::optional<Phrase> held; ///< The phrase in your hand
    float grip = 0.0F; ///< Where along it you have it
    int names = 0;
    glm::vec2 was { 0.0F }; ///< Your hand, a frame ago
    float speed = 0.0F;

    // Places

    float across(double matras, const Round& round) const
    {
        return -0.64F + 1.32F * std::clamp(matras / round.total(), 0.0, 1.0);
    }

    double matras(float x, const Round& round) const
    {
        return std::clamp((x + 0.64) / 1.32, 0.0, 1.0) * round.total();
    }

    /** @brief A tone, at some time. On the ground the time makes no difference. */
    glm::vec2 place(size_t tone, double when, const Ground& ground, const Round& round) const
    {
        const glm::vec2 there(across(when, round), ground.places[tone].y);
        return glm::mix(ground.places[tone], there, view);
    }

    // What your hand does

    /** @brief A slow hand slides from tone to tone. A quick one lands on them. */
    void hurry(glm::vec2 at, Shehnai& reed)
    {
        speed = std::max(60.0F * glm::distance(at, was), 0.9F * speed);
        was = at;
        reed.quick = glm::smoothstep(1.4F, 2.6F, speed);
    }

    void step(const Step& taken, glm::vec3 color, float seconds)
    {
        const float hang = get_uniform_random(0.05, 0.3);
        strands.push_back({ taken, color, hang, seconds });
    }

    void follow(Ground& ground, Hand& hand, Phrases& phrases, Choice& raga, Choice& taala,
        Round& round, Shehnai& reed)
    {
        choose(ground, raga, taala, round);
        if (hand.turns.exchange(false) && !hand.breathes && !hand.moves && struck.empty()) {
            hand.in_round = !hand.in_round;
        }
        if (hand.clears.exchange(false)) {
            clear(hand.in_round, ground, phrases);
        }
        if (hand.resets.exchange(false)) {
            ground.wished = ground.began;
            ground.settle_all(raga);
        }
        hurry(hand.at, reed);
        if (hand.in_round) {
            if (hand.points || !struck.empty()) {
                put(ground, hand, phrases, round, reed);
            } else {
                draw(ground, hand, phrases, round, reed);
            }
            carry(ground, hand, phrases, round);
            repeat(ground, hand, phrases, round);
        } else {
            walk(ground, hand, round, reed);
            move(ground, hand, raga);
        }
    }

    /** @brief Any number of ragas, and one taala at a time. */
    void choose(Ground& ground, const Choice& raga, Choice& taala, Round& round)
    {
        for (size_t i = 0; i < ragas.size(); ++i) {
            if (ticks[i] != raga.ticked(i)) {
                ticks[i] = raga.ticked(i);
                ground.settle_all(raga);
            }
        }
        for (size_t i = 0; i < taalas.size(); ++i) {
            if (taala.ticked(i) && i != round.taala) {
                taala.tick(round.taala, false);
                round.taala = i;
            }
        }
        if (!taala.ticked(round.taala)) {
            taala.tick(round.taala);
        }
    }

    void clear(bool in_round, Ground& ground, Phrases& phrases)
    {
        if (in_round) {
            phrases.clear();
        } else {
            ground.worn->fill(0.0);
            strands.clear();
        }
    }

    /** @brief On the ground: every step wears a path, and fades. */
    void walk(Ground& ground, Hand& hand, const Round& round, Shehnai& reed)
    {
        if (!hand.breathes) {
            return;
        }
        const glm::vec2 at = hand.at;
        const bool lands = reed.quick > 0.5;
        const size_t near = ground.nearest(at);
        const bool there = !lands || glm::distance(ground.places[near], at) < 0.12F;
        if (near != hand.tone && there) {
            reed.tongue = 0.75 * reed.quick;
            ground.wear(hand.tone, near, 0.6);
            step({ hand.tone, near, round.at, 0.35 / round.matra }, coral, 0.35F);
            hand.before = hand.tone.load();
            hand.tone = near;
        }
        const double sliding = ground.sounding(at);
        reed.toward = 293.7 * std::exp2(lands ? ground.pitch[hand.tone].load() : sliding);
    }

    void move(Ground& ground, const Hand& hand, const Choice& raga)
    {
        if (!hand.moves) {
            return;
        }
        const glm::vec2 at = hand.at;
        const double wish = std::clamp((at.y + 0.42) / 1.22, -0.43, 1.04);
        double& wished = ground.wished[hand.tone];
        if (std::abs(wish - wished) > 0.004) {
            way = wish > wished ? Way::Up : Way::Down;
            wished = wish;
            ground.aims[hand.tone] = ground.settle(wish, raga, way);
        }
        ground.across[hand.tone] = std::clamp(at.x, -0.62F, 0.68F);
    }

    /** @brief A new phrase begins here. On another it is an offshoot, and has that beginning. */
    void start(double when, glm::vec2 at, const Ground& ground, const Phrases& phrases,
        const Round& round)
    {
        draft = Phrase { .start = when };
        const Kept on = under(at, ground, phrases, round);
        const double into = on ? when - on->start : 0.0;
        if (on && into > 0.2 && into < on->lasts() - 0.2) {
            draft = on->branch(into);
        } else {
            draft.family = names;
        }
        draft.name = names++;
    }

    void keep(Phrases& phrases)
    {
        if (draft.lasts() - draft.fork > 0.4 && !draft.stops.empty()) {
            phrases.keep(draft);
        }
        draft = {};
    }

    /** @brief In the round: what you draw in one breath is a phrase, where you drew it. */
    void draw(Ground& ground, Hand& hand, Phrases& phrases, const Round& round, Shehnai& reed)
    {
        if (!hand.breathes) {
            if (drawing) {
                draft.find_stops(draft.fork);
                keep(phrases);
            }
            drawing = false;
            return;
        }
        const glm::vec2 at = hand.at;
        const Between where = ground.between(at.y);
        const double when = matras(at.x, round);
        if (!drawing) {
            drawing = true;
            start(when, at, ground, phrases, round);
        }
        if (draft.points.empty() || when - draft.start > draft.lasts() + 0.04) {
            draft.points.push_back({ std::max(0.0, when - draft.start), where });
        }
        reed.toward = 293.7 * std::exp2(ground.sounding(where));
        pass(where.nearest(), ground, hand);
    }

    /** @brief With Shift: each press puts one tone, on a half matra. Let go of Shift to keep it. */
    void put(Ground& ground, Hand& hand, Phrases& phrases, const Round& round, Shehnai& reed)
    {
        const glm::vec2 at = hand.at;
        if (hand.breathes) {
            const auto [when, tone] = snap(at, ground, round);
            if (struck.empty()) {
                start(when, at, ground, phrases, round);
            }
            if (putting >= 0.0) {
                struck.erase(putting);
            }
            putting = when;
            struck[when] = tone;
            reed.toward = 293.7 * std::exp2(ground.pitch[tone]);
            pass(tone, ground, hand);
            tie(round);
        } else {
            putting = -1.0;
        }
        if (!hand.points && !hand.breathes) {
            keep(phrases);
            struck.clear();
        }
    }

    std::pair<double, size_t> snap(glm::vec2 at, const Ground& ground, const Round& round) const
    {
        const double when = std::round(2.0 * matras(at.x, round)) / 2.0;
        return { std::min(when, round.total() - 0.5), ground.between(at.y).nearest() };
    }

    /** @brief One phrase out of the tones you have put. */
    void tie(const Round& round)
    {
        if (draft.fork > 0.0) {
            draft = draft.branch(draft.fork);
        } else {
            draft.points.clear();
            draft.stops.clear();
            draft.start = struck.begin()->first;
        }
        for (const auto& [when, tone] : struck) {
            if (when - draft.start >= draft.fork) {
                draft.strike(when - draft.start, tone);
            }
        }
        if (!draft.points.empty()) {
            const double end = std::min(draft.lasts() + 0.9, round.total() - draft.start);
            draft.points.push_back({ end, draft.points.back().where });
        }
    }

    void pass(size_t tone, Ground& ground, Hand& hand)
    {
        if (tone != hand.tone) {
            ground.wear(hand.tone, tone, 0.6);
            hand.before = hand.tone.load();
            hand.tone = tone;
        }
    }

    /** @brief A phrase can be said earlier or later. Carried off the bottom, it is let go. */
    void carry(const Ground& ground, const Hand& hand, Phrases& phrases, const Round& round)
    {
        const glm::vec2 at = hand.at;
        if (!hand.moves) {
            if (held && at.y < -0.88F) {
                phrases.let_go(*held);
            }
            held.reset();
            return;
        }
        const double when = matras(at.x, round);
        if (!held) {
            if (const Kept one = under(at, ground, phrases, round)) {
                held = *one;
                grip = when - one->start;
            }
            return;
        }
        double longest = 0.0;
        for (const auto& one : phrases.now()) {
            longest = std::max(longest, one->family == held->family ? one->lasts() : 0.0);
        }
        const double start = std::clamp(when - grip, 0.0, std::max(0.0, round.total() - longest));
        if (std::abs(start - held->start) > 0.02) {
            held->start = start;
            phrases.change(held->family, [start](Phrase& one) { one.start = start; });
        }
    }

    /** @brief The phrase you point at, so many times. It still ends where it ended. */
    void repeat(const Ground& ground, Hand& hand, Phrases& phrases, const Round& round)
    {
        const int times = hand.times.exchange(0);
        const Kept one = times > 0 ? under(hand.at, ground, phrases, round) : nullptr;
        if (one) {
            const double apart = std::ceil(2.0 * one->lasts() - 0.3) / 2.0;
            phrases.change(one->family, [=](Phrase& all) {
                all.times = times;
                all.apart = apart;
            });
        }
    }

    Kept under(glm::vec2 at, const Ground& ground, const Phrases& phrases, const Round& round) const
    {
        Kept best;
        float least = 0.09F;
        for (const auto& one : phrases.sayings()) {
            const double into = matras(at.x, round) - one.start;
            const float off = std::abs(ground.high(one.phrase->pitch(into, ground)) - at.y);
            if (into > -0.3 && into < one.lasts + 0.3 && off < least) {
                least = off;
                best = one.phrase;
            }
        }
        return best;
    }

    // The picture

    /** @brief The light of every ticked raga that has this pitch. Where two agree, it is both. */
    glm::vec3 whose(double pitch, const Choice& raga) const
    {
        glm::vec3 color(0.0F);
        for (size_t i = 0; i < ragas.size(); ++i) {
            const auto there = pitches(ragas[i], Way::Either);
            const auto same = [pitch](double other) { return std::abs(other - pitch) < 0.002; };
            if (raga.ticked(i) && std::ranges::any_of(there, same)) {
                color += ragas[i].color;
            }
        }
        const float most = std::max({ color.r, color.g, color.b });
        return most > 0.0F ? color / most : pale;
    }

    /** @brief While you move a tone, the places it could settle, in the light of their ragas. */
    void offer(const Ground& ground, const Hand& hand, const Choice& raga)
    {
        const float x = ground.across[hand.tone];
        for (size_t i = 0; i < ragas.size(); ++i) {
            if (raga.ticked(i)) {
                for (const double there : pitches(ragas[i], way)) {
                    threads.knot({ x, ground.high(there) }, 0.35F * ragas[i].color, 0.03F);
                }
            }
        }
        threads.thread(ground.places[hand.tone], hand.at, 0.0F, 0.4F * pale, 0.012F);
    }

    /** @brief Each tone as a strand, a piece for each part of the taala, pale where it is empty. */
    void show_round(const Ground& ground, const Choice& raga, const Round& round)
    {
        const Taala& taala = round.turns();
        for (size_t i = 0; i < 9; ++i) {
            const glm::vec3 color = glm::mix(whose(ground.aims[i], raga), taala.color, 0.35F);
            double from = 0.0;
            for (int time = 0; time < taala.times; ++time) {
                for (size_t part = 0; part < taala.parts.size(); ++part) {
                    const double to = from + taala.parts[part];
                    const float light = (taala.empty[part] ? 0.1F : 0.34F) * (i == 1 ? 1.6F : 1.0F);
                    threads.thread(place(i, from, ground, round), place(i, to, ground, round), 0.0F,
                        view * light * color, i == 1 ? 0.013F : 0.009F);
                    from = to;
                }
            }
        }
    }

    /**
     * @brief A phrase, as the shape you drew. On the ground, as the cords it goes along.
     * @param run Matras into it that the light has come, or none below nothing
     */
    void show_phrase(const Saying& saying, float light, float run, const Ground& ground,
        const Round& round)
    {
        const Phrase& one = *saying.phrase;
        const glm::vec3 color = light * kinds[one.family % kinds.size()];
        const double first = run >= 0.0F ? 0.0 : one.fork; // the beginning belongs to another
        const double length = saying.lasts - first;
        if (view > 0.02F && length > 0.0) {
            std::vector<glm::vec2> places;
            for (int i = 0; i <= 64; ++i) {
                const double when = first + length * i / 64.0;
                places.emplace_back(
                    across(saying.start + when, round), ground.high(one.pitch(when, ground)));
            }
            threads.line(places, view * color, 0.02F, run >= 0.0F ? run / length : 2.0F);
            for (const auto& stop : one.stops) {
                if (stop.when >= first && stop.when < saying.lasts) {
                    const float y = ground.high(ground.pitch[stop.tone]);
                    const float at = across(saying.start + stop.when, round);
                    threads.knot({ at, y }, view * color, 0.03F);
                }
            }
        }
        for (size_t i = 1; i < one.stops.size() && view < 0.98F; ++i) {
            const auto &from = one.stops[i - 1], &to = one.stops[i];
            if (from.tone != to.tone && to.when >= first) {
                const float part = (run - from.when) / (to.when - from.when);
                threads.thread(ground.places[from.tone], ground.places[to.tone], 0.12F * slack,
                    (1.0F - view) * 0.7F * color, 0.022F, run >= 0.0F ? part : 2.0F);
            }
        }
    }

    void show(const Ground& ground, const Hand& hand, const Phrases& phrases, const Choice& raga,
        const Round& round, const Sitar& sitar, float seconds)
    {
        // Slack when a phrase has been, and drawn tight when the next is near.
        const float ease = 1.0F - std::exp(-9.0F * seconds);
        slack += ease * (0.1F + 1.7F * sitar.open - slack);
        view += (1.0F - std::exp(-7.0F * seconds)) * ((hand.in_round ? 1.0F : 0.0F) - view);

        for (; heard < sitar.taken; ++heard) {
            const Step& taken = sitar.steps[heard % sitar.steps.size()];
            step(taken, amber, taken.lasts * round.matra);
        }
        show_round(ground, raga, round);
        for (auto& one : strands) {
            one.age += seconds;
            const float left = std::exp(-one.age / 6.0F);
            const auto& [from, to, when, lasts] = one.step;
            threads.thread(place(from, when, ground, round), place(to, when + lasts, ground, round),
                (1.0F - view) * slack * one.hang, 0.85F * left * one.color,
                0.008F + 0.014F * left, one.age / one.seconds);
        }
        std::erase_if(strands, [](const Strand& one) { return one.age > 22.0F; });

        const Kept over = hand.in_round ? under(hand.at, ground, phrases, round) : nullptr;
        for (const auto& one : phrases.sayings()) {
            const bool said = sitar.saying == one.phrase->name && sitar.from == one.start;
            const bool last = one.start == one.phrase->start;
            const float light = said ? 1.0F : over == one.phrase ? 0.8F : last ? 0.5F : 0.3F;
            show_phrase(one, light, said ? sitar.run.load() : -1.0F, ground, round);
        }
        if (draft.points.size() > 1) {
            const Kept drawn = std::make_shared<const Phrase>(draft);
            show_phrase({ drawn, draft.start, draft.lasts() }, 0.9F, -1.0F, ground, round);
        }
        if (hand.points && hand.in_round) {
            const auto [when, tone] = snap(hand.at, ground, round);
            threads.knot(place(tone, when, ground, round), 0.7F * pale, 0.035F);
        }
        show_hand(ground, hand, raga);
        show_tones(ground, hand, raga, sitar, round);
        threads.show();
    }

    void show_hand(const Ground& ground, const Hand& hand, const Choice& raga)
    {
        if (hand.breathes) {
            threads.knot(hand.at, 0.8F * pale, 0.022F);
            if (!hand.in_round) {
                threads.thread(ground.places[hand.tone], hand.at, 0.1F, 0.8F * pale, 0.02F);
            }
        }
        if (hand.moves && !hand.in_round) {
            offer(ground, hand, raga);
        }
    }

    void show_tones(const Ground& ground, const Hand& hand, const Choice& raga, const Sitar& sitar,
        const Round& round)
    {
        for (size_t i = 0; i < 9; ++i) {
            const bool yours = hand.breathes && i == hand.tone;
            const bool its = heard > 0 && i == sitar.steps[(heard - 1) % sitar.steps.size()].from;
            lit[i] = yours || its ? 1.0F : 0.94F * lit[i];
            const glm::vec3 color = whose(ground.aims[i], raga);
            const float size = (i == 1 ? 0.085F : 0.055F) + 0.03F * lit[i];
            threads.knot(place(i, 0.0, ground, round), (0.28F + 0.72F * lit[i]) * color,
                size * (1.0F - 0.45F * view));
        }
        // Home, on sam: everybody's light, for as long as it takes to hear it.
        const float sam = std::exp(-2.2 * round.at);
        threads.knot(place(1, 0.0, ground, round), sam * round.turns().color, 0.08F + 0.07F * sam);
    }
};

void listen(std::shared_ptr<Core::Window> window, const Ground& ground, const Choice& raga,
    const Choice& taala, Round& round, Hand& hand)
{
    const auto move = [&hand, window](double x, double y) {
        hand.at = glm::vec2(normalize_coords(x, y, window));
    };
    const auto starts = [&hand, &ground, &raga, &taala, move](std::atomic<bool>& what) {
        return [&hand, &ground, &raga, &taala, &what, move](double x, double y) {
            move(x, y);
            if (raga.covers(hand.at) || taala.covers(hand.at)) {
                return; // that was for a box
            }
            const glm::vec2 at = hand.at;
            hand.tone = hand.in_round ? ground.between(at.y).nearest() : ground.nearest(at);
            what = true;
        };
    };
    const auto ends = [](std::atomic<bool>& what) {
        return [&what](double, double) { what = false; };
    };
    on_mouse_drag(window, IO::MouseButtons::Left, move, starts(hand.breathes), ends(hand.breathes));
    on_mouse_drag(window, IO::MouseButtons::Right, move, starts(hand.moves), ends(hand.moves));
    on_mouse_move(window, move);
    for (const auto shift : { IO::Keys::LShift, IO::Keys::RShift }) {
        on_key_pressed(window, shift, [&hand] { hand.points = true; });
        on_key_released(window, shift, [&hand] { hand.points = false; });
    }
    on_key_pressed(window, IO::Keys::N1, [&hand] { hand.times = 1; });
    on_key_pressed(window, IO::Keys::N2, [&hand] { hand.times = 2; });
    on_key_pressed(window, IO::Keys::N3, [&hand] { hand.times = 3; });
    on_key_pressed(window, IO::Keys::N4, [&hand] { hand.times = 4; });
    on_key_pressed(window, IO::Keys::Tab, [&hand] { hand.turns = true; });
    on_key_pressed(window, IO::Keys::C, [&hand] { hand.clears = true; });
    on_key_pressed(window, IO::Keys::R, [&hand] { hand.resets = true; });
    on_key_pressed(window, IO::Keys::Up, [&round] {
        round.matra = std::max(0.1, round.matra * 0.88);
    });
    on_key_pressed(window, IO::Keys::Down, [&round] {
        round.matra = std::min(0.9, round.matra / 0.88);
    });
}

/**
 * @brief A few phrases that always come back, and everything that can happen between them.
 *
 * Tab goes between the ground and the round. On the ground your breath wears paths for the sitar to
 * wander in. In the round, draw a phrase and it is said there every time. With Shift, put it down
 * tone by tone. Draw another over it, or out of it, and they take turns. Point at one and press 1
 * to 4, and it is said that many times and ends where it ended. Right moves a tone or a phrase, and
 * a phrase carried off the bottom is let go. Up and Down are quicker and slower. C clears what you
 * are looking at, R puts the tones back.
 */
void compose()
{
    auto window = create_window({ .title = "In a taala", .width = 1280, .height = 720 });
    window->show();

    auto& players = make_persistent<Players>();
    auto& raga = make_persistent<Choice>(window, "ragas", -0.97F, ragas);
    auto& taala = make_persistent<Choice>(window, "taalas", 0.74F, taalas);
    raga.tick(0);
    taala.tick(0);
    auto& round = make_persistent<Round>();
    auto& ground = make_persistent<Ground>();
    auto& phrases = make_persistent<Phrases>();
    auto& hand = make_persistent<Hand>();
    auto& sitar = make_persistent<Sitar>(ground);
    auto& weave = make_persistent<Weave>(Weave { .threads = Threads(window) });
    listen(window, ground, raga, taala, round, hand);

    schedule_metro(0.01, [&] {
        auto& reed = players.shehnai;
        const double breath = hand.breathes ? 0.54 : 0.0;
        if (breath != reed.breath) {
            reed.play({ std::exp2(ground.pitch[hand.tone].load()), breath, 0.0 });
        }
        for (size_t i = 0; i < 9; ++i) {
            const double hz = 293.7 * std::exp2(ground.pitch[i].load());
            if (std::abs(hz - players.strings[i]->tuned) > 0.05) {
                players.strings[i]->tune(hz);
            }
        }
        round.go_on(0.01);
        sitar.go_on(ground, phrases, round, hand.breathes, players.strings);
        sitar.lost(ground, hand.before);
    }, "play");

    schedule_metro(1.0 / 60.0, [&] {
        weave.follow(ground, hand, phrases, raga, taala, round, players.shehnai);
        weave.show(ground, hand, phrases, raga, round, sitar, 1.0F / 60.0F);
        ground.go_on(1.0 / 60.0);
    }, "picture", Vruta::ProcessingToken::FRAME_ACCURATE);
}
