#include "players.hpp"
#include "threads.hpp"

#include "MayaFlux/Nodes/Network/Operators/WalkOperator.hpp"

using Kinesis::Stochastic::Weights;
using Nodes::Network::RelationNetwork;
using Nodes::Network::WalkOperator;

void settings()
{
}

/** @brief Your hand is the breath. Where it began, and where it is now. */
struct Hand {
    std::atomic<bool> holds {};
    std::atomic<size_t> from { 1 };
    std::atomic<glm::vec2> at { glm::vec2(0.0F) };
};

/** @brief Nine tones, the second of them home, and the cords between them. A cord goes one way. */
struct Ground {
    const std::vector<double> tones { 0.75, 1.0, 1.125, 1.2, 1.333, 1.5, 1.667, 1.8, 2.0 };
    const std::vector<glm::vec2> places { { -0.5F, -0.78F }, { 0.0F, -0.6F }, { 0.5F, -0.42F },
        { -0.4F, -0.25F }, { 0.08F, -0.02F }, { -0.42F, 0.25F }, { 0.52F, 0.32F },
        { -0.06F, 0.5F }, { 0.3F, 0.8F } };

    std::shared_ptr<Weights> cords = std::make_shared<Weights>(9, 9);
    std::shared_ptr<RelationNetwork> all = vega.RelationNetwork();
    std::shared_ptr<WalkOperator> walk;
    std::atomic<size_t> here { 1 };
    std::atomic<bool> sounds {};
    double left = 0.0; ///< Seconds of this tone

    Ground()
    {
        tie();
        for (size_t i = 0; i < 9; ++i) {
            all->add_slot();
        }
        walk = all->add<WalkOperator>(cords, WalkOperator::Pick {}, 0U, 1U);
    }

    /** @brief The cords it begins with: up by one road, and down by another. */
    void tie()
    {
        const std::vector<std::pair<size_t, size_t>> tied { { 0, 1 }, { 1, 3 }, { 3, 4 }, { 4, 5 },
            { 5, 7 }, { 7, 8 }, { 8, 7 }, { 7, 6 }, { 6, 5 }, { 5, 4 }, { 4, 3 }, { 3, 2 },
            { 2, 1 }, { 1, 0 } };
        cords->fill(0.0);
        cords->apply_edges(tied, 1.0, false, false);
    }

    /** @brief A hundred times a second. While you hold, it walks. When you let go, it stops. */
    void go_on(const Hand& hand, Shehnai& reed)
    {
        const bool began = hand.holds && !sounds;
        left -= 0.01;
        if (sounds && !hand.holds) {
            reed.play({ tones[here], 0.0, 0.0 });
        }
        sounds = hand.holds.load();
        if (began) {
            walk->jump(hand.from);
        } else if (sounds && left <= 0.0) {
            walk->advance();
        } else {
            return;
        }
        here = walk->current();
        left = here == 1 ? 1.2 : get_uniform_random(0.0, 1.0) < 0.6 ? 0.35 : 0.8;
        reed.play({ tones[here], 0.54, left });
    }

    size_t nearest(glm::vec2 to) const
    {
        const auto far = [to](glm::vec2 place) { return glm::distance(place, to); };
        return std::ranges::min_element(places, {}, far) - places.begin();
    }
};

/** @brief Hold a tone and it sounds. Let go on another, and a cord to it is tied or cut. */
void listen(std::shared_ptr<Core::Window> window, Ground& ground, Hand& hand)
{
    const auto move = [&hand, window](double x, double y) {
        hand.at = glm::vec2(normalize_coords(x, y, window));
    };
    const auto start = [&hand, &ground, move](double x, double y) {
        move(x, y);
        hand.from = ground.nearest(hand.at);
        hand.holds = true;
    };
    const auto end = [&hand, &ground](double, double) {
        const size_t to = ground.nearest(hand.at);
        hand.holds = false;
        if (to != hand.from) {
            auto cord = (*ground.cords)(hand.from, to);
            cord = cord > 0.0 ? 0.0 : 1.0;
        }
    };
    on_mouse_drag(window, IO::MouseButtons::Left, move, start, end);
    on_key_pressed(window, IO::Keys::C, [&ground] { ground.cords->fill(0.0); });
    on_key_pressed(window, IO::Keys::R, [&ground] { ground.tie(); });
}

/** @brief Every cord a thread, every tone a knot. */
struct Picture {
    Threads threads;
    std::vector<float> lit = std::vector<float>(9);

    void show(const Ground& ground, const Hand& hand)
    {
        const glm::vec3 coral(0.93F, 0.5F, 0.44F), pale(1.0F, 0.88F, 0.74F);
        for (size_t a = 0; a < 9; ++a) {
            for (size_t b = 0; b < 9; ++b) {
                if (ground.cords->get(a, b) > 0.0) {
                    const bool from_here = a == ground.here && ground.sounds;
                    const float bright = from_here ? 0.8F : 0.32F;
                    threads.thread(ground.places[a], ground.places[b], 0.12F,
                        bright * coral, 0.016F);
                }
            }
        }
        if (hand.holds) {
            threads.thread(ground.places[hand.from], hand.at, 0.12F, 0.7F * pale, 0.018F);
            threads.knot(hand.at, 0.7F * pale, 0.02F);
        }
        for (size_t i = 0; i < 9; ++i) {
            lit[i] = i == ground.here && ground.sounds ? 1.0F : 0.94F * lit[i];
            threads.knot(ground.places[i], (0.3F + 0.7F * lit[i]) * pale,
                (i == 1 ? 0.085F : 0.055F) + 0.03F * lit[i]);
        }
        threads.show();
    }
};

/** @brief Nobody wrote a phrase. There are tones, cords, and your breath. C cuts them all. */
void compose()
{
    auto window = create_window({ .title = "Tied", .width = 1280, .height = 720 });
    window->show();

    auto& players = make_persistent<Players>();
    auto& ground = make_persistent<Ground>();
    auto& hand = make_persistent<Hand>();
    auto& picture = make_persistent<Picture>(Threads(window));
    listen(window, ground, hand);

    schedule_metro(0.01, [&] { ground.go_on(hand, players.shehnai); }, "walk");
    schedule_metro(1.0 / 60.0, [&] { picture.show(ground, hand); }, "picture",
        Vruta::ProcessingToken::FRAME_ACCURATE);
}
