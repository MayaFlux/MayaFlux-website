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
    std::atomic<bool> holds {}, resets {};
    std::atomic<size_t> from { 1 };
    std::atomic<glm::vec2> at { glm::vec2(0.0F) };
};

/** @brief Nine tones, the second of them home. The nearer two are, the more they draw. */
struct Ground {
    const std::vector<double> tones { 0.75, 1.0, 1.125, 1.2, 1.333, 1.5, 1.667, 1.8, 2.0 };
    const std::vector<glm::vec2> began { { -0.5F, -0.78F }, { 0.0F, -0.6F }, { 0.5F, -0.42F },
        { -0.4F, -0.25F }, { 0.08F, -0.02F }, { -0.42F, 0.25F }, { 0.52F, 0.32F },
        { -0.06F, 0.5F }, { 0.3F, 0.8F } };
    std::vector<glm::vec2> places = began;

    /// What was just heard draws less, for a while
    std::vector<double> fresh = std::vector<double>(9, 1.0);
    std::shared_ptr<Weights> draws = std::make_shared<Weights>(9, 9);
    std::shared_ptr<RelationNetwork> all = vega.RelationNetwork();
    std::shared_ptr<WalkOperator> walk;
    std::atomic<size_t> here { 1 };
    std::atomic<bool> sounds {};
    double left = 0.0; ///< Seconds of this tone

    Ground()
    {
        for (size_t i = 0; i < 9; ++i) {
            all->add_slot();
        }
        walk = all->add<WalkOperator>(draws, WalkOperator::Pick {}, 0U, 1U);
    }

    /** @brief Once a frame: how strongly each tone draws every other, from where they stand now. */
    void draw(double seconds)
    {
        for (size_t to = 0; to < 9; ++to) {
            fresh[to] = to == here && sounds ? 0.1 : std::min(1.0, fresh[to] + 0.2 * seconds);
            for (size_t from = 0; from < 9; ++from) {
                const double far = glm::distance(places[from], places[to]) / 0.42;
                (*draws)(from, to) = from == to ? 0.0 : fresh[to] * std::exp(-far * far);
            }
        }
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

/** @brief Hold a tone and it sounds, and goes wherever you take it. */
void listen(std::shared_ptr<Core::Window> window, const Ground& ground, Hand& hand)
{
    const auto move = [&hand, window](double x, double y) {
        hand.at = glm::vec2(normalize_coords(x, y, window));
    };
    const auto start = [&hand, &ground, move](double x, double y) {
        move(x, y);
        hand.from = ground.nearest(hand.at);
        hand.holds = true;
    };
    const auto end = [&hand](double, double) { hand.holds = false; };
    on_mouse_drag(window, IO::MouseButtons::Left, move, start, end);
    on_key_pressed(window, IO::Keys::R, [&hand] { hand.resets = true; });
}

/** @brief Every pull a thread, as clear as it is strong. */
struct Picture {
    Threads threads;
    std::vector<float> lit = std::vector<float>(9);

    void show(const Ground& ground)
    {
        const glm::vec3 coral(0.93F, 0.5F, 0.44F), pale(1.0F, 0.88F, 0.74F);
        for (size_t a = 0; a < 9; ++a) {
            for (size_t b = 0; b < 9; ++b) {
                const float strong = std::sqrt(ground.draws->get(a, b));
                if (strong > 0.14F) {
                    const bool from_here = a == ground.here && ground.sounds;
                    const float bright = strong * (from_here ? 1.0F : 0.35F);
                    threads.thread(ground.places[a], ground.places[b], 0.12F, bright * coral,
                        0.006F + 0.016F * strong);
                }
            }
        }
        for (size_t i = 0; i < 9; ++i) {
            lit[i] = i == ground.here && ground.sounds ? 1.0F : 0.94F * lit[i];
            threads.knot(ground.places[i], (0.3F + 0.7F * lit[i]) * pale,
                (i == 1 ? 0.085F : 0.055F) + 0.03F * lit[i]);
        }
        threads.show();
    }
};

/** @brief No cords. Bring two tones together and the music leans that way. R puts them back. */
void compose()
{
    auto window = create_window({ .title = "Pulled", .width = 1280, .height = 720 });
    window->show();

    auto& players = make_persistent<Players>();
    auto& ground = make_persistent<Ground>();
    auto& hand = make_persistent<Hand>();
    auto& picture = make_persistent<Picture>(Threads(window));
    listen(window, ground, hand);

    schedule_metro(0.01, [&] { ground.go_on(hand, players.shehnai); }, "walk");
    schedule_metro(1.0 / 60.0, [&] {
        if (hand.resets.exchange(false)) {
            ground.places = ground.began;
        }
        if (hand.holds) {
            ground.places[hand.from] = hand.at;
        }
        ground.draw(1.0 / 60.0);
        picture.show(ground);
    }, "picture", Vruta::ProcessingToken::FRAME_ACCURATE);
}
