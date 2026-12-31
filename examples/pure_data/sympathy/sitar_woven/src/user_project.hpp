#include "players.hpp"
#include "threads.hpp"

#include "MayaFlux/Nodes/Network/Operators/WalkOperator.hpp"

using Kinesis::Stochastic::Weights;
using Nodes::Network::RelationNetwork;
using Nodes::Network::WalkOperator;

void settings()
{
}

/** @brief Your hand is the breath, and you are the reed. */
struct Hand {
    std::atomic<bool> breathes {}, clears {};
    std::atomic<size_t> tone { 1 }, before { 1 }; ///< The one you are at, and the one you came from
    std::atomic<glm::vec2> at { glm::vec2(0.0F) };
};

/** @brief Nine tones, and how worn the way from each to each is. It is worn by you. */
struct Ground {
    const std::vector<double> tones { 0.75, 1.0, 1.125, 1.2, 1.333, 1.5, 1.667, 1.8, 2.0 };
    const std::vector<glm::vec2> places { { -0.5F, -0.78F }, { 0.0F, -0.6F }, { 0.5F, -0.42F },
        { -0.4F, -0.25F }, { 0.08F, -0.02F }, { -0.42F, 0.25F }, { 0.52F, 0.32F },
        { -0.06F, 0.5F }, { 0.3F, 0.8F } };
    std::shared_ptr<Weights> worn = std::make_shared<Weights>(9, 9);

    size_t nearest(glm::vec2 to) const
    {
        const auto far = [to](glm::vec2 place) { return glm::distance(place, to); };
        return std::ranges::min_element(places, {}, far) - places.begin();
    }

    /** @brief The pitch where your hand is. Between two tones it is between them. */
    double pitch(glm::vec2 at) const
    {
        double sum = 0.0, all = 1e-300;
        for (size_t i = 0; i < 9; ++i) {
            const double near = std::exp(-glm::distance(places[i], at) / 0.05);
            sum += near * std::log2(tones[i]);
            all += near;
        }
        return std::exp2(sum / all);
    }

    /** @brief What nobody walks is forgotten. */
    void forget(double seconds)
    {
        for (size_t from = 0; from < 9; ++from) {
            for (size_t to = 0; to < 9; ++to) {
                const double still = worn->get(from, to) * std::exp(-seconds / 5.0);
                (*worn)(from, to) = still < 0.05 ? 0.0 : still;
            }
        }
    }
};

/** @brief It goes only where you have been. When your paths have faded, it has nowhere to go. */
struct Sitar {
    std::shared_ptr<RelationNetwork> all = vega.RelationNetwork();
    std::shared_ptr<WalkOperator> walk;
    std::atomic<size_t> here { 1 }, before { 1 }, steps { 0 };
    double left = 0.0; ///< Seconds until the next step

    explicit Sitar(const Ground& ground)
    {
        for (size_t i = 0; i < 9; ++i) {
            all->add_slot();
        }
        walk = all->add<WalkOperator>(ground.worn, WalkOperator::Pick {}, 0U, 1U);
    }

    void go_on(const Hand& hand, std::vector<String*>& strings)
    {
        left -= 0.01;
        if (left > 0.0) {
            return;
        }
        left = get_uniform_random(0.0, 1.0) < 0.6 ? 0.35 : 0.7;
        const size_t from = walk->current(), to = walk->advance();
        if (to == from) {
            walk->jump(hand.before); // no way on from here, so look where you set out
            return;
        }
        strings[to + 1]->pluck();
        before = from;
        here = to;
        ++steps;
    }
};

/** @brief One step that somebody took. It hangs a little differently each time. */
struct Strand {
    size_t from, to;
    glm::vec3 color;
    float hang, age = 0.0F;
};

/** @brief Everything that has been walked, and the picture of it. */
struct Weave {
    const glm::vec3 coral { 0.95F, 0.46F, 0.4F }, amber { 0.95F, 0.64F, 0.24F };
    const glm::vec3 pale { 1.0F, 0.88F, 0.74F };
    Threads threads;
    std::vector<Strand> strands;
    std::vector<float> lit = std::vector<float>(9);
    size_t heard = 0; ///< Steps of the sitar that have a strand

    void step(size_t from, size_t to, glm::vec3 color)
    {
        const float hang = get_uniform_random(0.05, 0.3);
        strands.push_back({ from, to, color, hang });
    }

    /** @brief Once a frame, what your hand has done since the last one. */
    void follow(Ground& ground, Hand& hand, Shehnai& reed)
    {
        if (hand.clears.exchange(false)) {
            ground.worn->fill(0.0);
            strands.clear();
        }
        const size_t near = ground.nearest(hand.at);
        if (!hand.breathes) {
            return;
        }
        reed.toward = 293.7 * ground.pitch(hand.at);
        if (near != hand.tone) {
            const double worn = ground.worn->get(hand.tone, near);
            (*ground.worn)(hand.tone, near) = std::min(1.0, worn + 0.6);
            step(hand.tone, near, coral);
            hand.before = hand.tone.load();
            hand.tone = near;
        }
    }

    void show(const Ground& ground, const Hand& hand, const Sitar& sitar, float seconds)
    {
        if (sitar.steps != heard) {
            heard = sitar.steps;
            step(sitar.before, sitar.here, amber);
        }
        for (auto& one : strands) {
            one.age += seconds;
            const float left = std::exp(-one.age / 7.0F);
            threads.thread(ground.places[one.from], ground.places[one.to], one.hang,
                0.85F * left * one.color, 0.008F + 0.014F * left, one.age / 0.35F);
        }
        std::erase_if(strands, [](const Strand& one) { return one.age > 24.0F; });
        if (hand.breathes) {
            threads.thread(ground.places[hand.tone], hand.at, 0.1F, 0.8F * pale, 0.02F);
            threads.knot(hand.at, 0.8F * pale, 0.022F);
        }
        for (size_t i = 0; i < 9; ++i) {
            const bool yours = hand.breathes && i == hand.tone;
            const bool its = !strands.empty() && i == sitar.here;
            lit[i] = yours || its ? 1.0F : 0.94F * lit[i];
            const glm::vec3 color = its && !yours ? amber : pale;
            threads.knot(ground.places[i], (0.28F + 0.72F * lit[i]) * color,
                (i == 1 ? 0.085F : 0.055F) + 0.03F * lit[i]);
        }
        threads.show();
    }
};

void listen(std::shared_ptr<Core::Window> window, const Ground& ground, Hand& hand)
{
    const auto move = [&hand, window](double x, double y) {
        hand.at = glm::vec2(normalize_coords(x, y, window));
    };
    const auto start = [&hand, &ground, move](double x, double y) {
        move(x, y);
        hand.tone = ground.nearest(hand.at);
        hand.breathes = true;
    };
    const auto end = [&hand](double, double) { hand.breathes = false; };
    on_mouse_drag(window, IO::MouseButtons::Left, move, start, end);
    on_key_pressed(window, IO::Keys::C, [&hand] { hand.clears = true; });
}

/**
 * @brief It is silent until you breathe. You wear the paths, and the sitar finds them.
 *
 * Hold to breathe, and move from tone to tone. C clears the paths.
 */
void compose()
{
    auto window = create_window({ .title = "Woven", .width = 1280, .height = 720 });
    window->show();

    auto& players = make_persistent<Players>();
    auto& ground = make_persistent<Ground>();
    auto& hand = make_persistent<Hand>();
    auto& sitar = make_persistent<Sitar>(ground);
    auto& weave = make_persistent<Weave>(Weave { .threads = Threads(window) });
    listen(window, ground, hand);

    schedule_metro(0.01, [&] {
        auto& reed = players.shehnai;
        const double breath = hand.breathes ? 0.54 : 0.0;
        if (breath != reed.breath) {
            reed.play({ ground.tones[hand.tone], breath, 0.0 });
        }
        sitar.go_on(hand, players.strings);
    }, "play");

    schedule_metro(1.0 / 60.0, [&] {
        weave.follow(ground, hand, players.shehnai);
        weave.show(ground, hand, sitar, 1.0F / 60.0F);
        ground.forget(1.0 / 60.0);
    }, "picture", Vruta::ProcessingToken::FRAME_ACCURATE);
}
