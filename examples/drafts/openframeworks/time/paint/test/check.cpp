#include "MayaFlux/Vruta/Scheduler.hpp"
#include "hand.hpp"
#include "hear.hpp"
#include <fstream>

/** The painting without a screen or a sound, lived through as fast as it goes. */
struct Quiet {
    Readers on;
    std::shared_ptr<Vruta::TaskScheduler> tasks = std::make_shared<Vruta::TaskScheduler>(48000);
    Hand hand { on };
    std::vector<double> left = std::vector<double>(400), right;
    double now {}, loudest {};
    int frame {};
    explicit Quiet(const Words& words, std::initializer_list<int> sings)
    {
        on.takes(words);
        for (int who : sings)
            on.sings[who] = true;
        for (int who = 0; who < painting.voices; ++who)
            tasks->add_task(std::make_shared<Vruta::SoundRoutine>(reads(on, who)), std::format("voice {}", who), true);
    }
    void live(double seconds, std::function<bool()> until = [] { return false; }, std::function<void()> each = [] { })
    {
        for (const double end = now + seconds; now < end && !until(); now += 400.0 / 48000.0) {
            tasks->process_token(Vruta::ProcessingToken::SAMPLE_ACCURATE, 400);
            hear(on.air, left, right);
            for (double s : left)
                loudest = std::max(loudest, std::abs(s));
            if (++frame % 2 == 0)
                hand.moment(1.0F / 60.0F);
            each();
        }
    }
    int painted(int who) const { return std::ranges::count_if(on.canvas.said[who], [](auto& s) { return s.painted.load(); }); }
};

int main(int, char* argv[])
{
    std::ifstream in(argv[1], std::ios::binary);
    in.seekg(44);
    std::vector<int16_t> raw(48000 * 90);
    in.read(reinterpret_cast<char*>(raw.data()), raw.size() * 2);
    raw.resize(in.gcount() / 2);
    std::vector<double> voice(raw.begin(), raw.end());
    for (auto& s : voice)
        s /= 32768.0;
    const Words words(std::move(voice), 48000.0);
    const int part = std::atoi(argv[2]);
    int wrong = 0;
    const auto want = [&wrong](bool ok, const std::string& what) { std::cout << (ok ? "ok    " : "WRONG ") << what << "\n"; wrong += !ok; };
    const auto random = [](double from, double to) { return get_uniform_random(from, to); };

    if (part == 0) { // a word is where it was painted, for as long as the hand was there, and in its place in the line
        Quiet q(words, { 0 });
        q.live(1.0);
        q.hand.press(q.on.canvas.lines[0][3].path[5]);
        const auto from = q.hand.at;
        want(q.hand.who == 0 && q.hand.word == 3 && q.on.taken == 0, "pressing on a word takes that word");
        for (int i = 0; i < 100; ++i) { // slowly, a little more than two seconds for one syllable
            q.hand.move(from + glm::vec2(0.0027F * i, 0.0F));
            q.live(1.0 / 45.0);
        }
        const bool still = q.hand.word == 3 || q.hand.word == 4;
        q.hand.release();
        const double lasts = q.on.canvas.said[0][3].lasts;
        want(still && lasts > 1.6 && lasts < 2.6, std::format("a slow hand makes it last {:.1f} s", lasts));
        std::vector<int> order;
        double in_it = 0.0, x = 0.0;
        q.live(30.0, [] { return false; }, [&] {
            const int at = q.on.at[0];
            if (order.empty() || order.back() != at)
                order.push_back(at);
            if (at == 3 && order.size() > 3 && order.size() < 14) {
                in_it += 400.0 / 48000.0;
                x = 1.5 * q.on.air.places[0].side;
            }
        });
        bool follows = order.size() > 12;
        for (size_t i = 1; i < order.size(); ++i)
            follows = follows && order[i] == (order[i - 1] + 1) % painting.words;
        want(follows, "it is still said in its place in the line");
        want(std::abs(in_it - lasts) < 0.5, std::format("and for as long as it was painted, {:.1f} s", in_it));
        want(std::abs(x - q.on.canvas.said[0][3].to_x) < 0.08, "and heard where it was put");
    }
    if (part == 1) { // it wears off by being said, and goes home
        Quiet q(words, { 2 });
        q.on.rests = 0.0;
        q.hand.make({ { q.on.canvas.lines[2][1].path[0], { -0.5F, 0.2F }, { 0.2F, 0.2F }, { 0.6F, 0.1F } }, 1.2 });
        q.live(1.4);
        const int many = q.painted(2);
        const double begun = q.now;
        q.live(400.0, [&] { return q.painted(2) == 0; });
        const double took = q.now - begun;
        q.live(8.0);
        float furthest = 0.0F;
        for (auto& dab : q.on.canvas.lines[2])
            for (int i = 0; i < painting.points; ++i)
                furthest = std::max(furthest, glm::distance(dab.path[i], dab.home[i]));
        want(many > 3 && q.painted(2) == 0, std::format("{} words painted, all worn off after {:.0f} s", many, took));
        want(furthest < 0.01F, "and the paint is back where it was");
    }
    if (part == 2) { // over others
        Quiet q(words, { 0, 1, 2, 3, 4 });
        q.live(0.5);
        const double before = q.on.canvas.said[1][5].lasts;
        const auto middle = q.on.canvas.lines[1][5].path[5];
        q.hand.press(q.on.canvas.lines[4][2].path[4]);
        const int who = q.hand.who;
        for (int i = 0; i <= 60; ++i) {
            q.hand.move(glm::mix(glm::vec2(middle.x, middle.y - 0.5F), middle + glm::vec2(0.0F, 0.3F), i / 60.0F));
            q.live(1.0 / 60.0);
        }
        q.hand.release();
        want(who == 4 && q.painted(1) > 0 && q.on.canvas.lines[1][5].path[5].y > middle.y + 0.05F, "whoever is painted over is taken along");
        want(q.on.canvas.said[1][5].height > 0.0 && q.on.canvas.said[1][5].lasts > before, "and sings it, longer than before");
        q.hand.rub(q.on.canvas.lines[1][5].path[5]);
        want(!q.on.canvas.said[1][5].painted, "until it is rubbed out");
    }
    if (part == 3) { // somebody who cannot keep their hand still
        Quiet q(words, { 0, 1, 2, 3, 4 });
        bool fine = true;
        for (int i = 0; i < 1500; ++i) {
            const glm::vec2 at { random(-2.0, 2.0), random(-1.1, 1.1) };
            const int what = random(0.0, 10.0);
            if (what < 3)
                q.hand.press(at);
            else if (what < 8)
                for (int j = 0; j < 8; ++j)
                    q.hand.move(q.hand.at + glm::vec2(random(-0.2, 0.2), random(-0.2, 0.2)));
            else if (what < 9)
                q.hand.release();
            else
                q.hand.rub(at);
            q.live(random(0.0, 0.05));
        }
        q.hand.release();
        for (auto& line : q.on.canvas.lines)
            for (auto& dab : line)
                for (auto& p : dab.path)
                    fine = fine && std::isfinite(p.x + p.y) && glm::length(p) < 20.0F;
        want(fine && q.loudest < 0.95, std::format("fifteen hundred hasty moves, loudest {:.2f}", q.loudest));
        q.loudest = 0.0;
        q.live(12.0);
        want(q.on.taken == -1 && q.loudest > 0.02, "and they read on after it");
    }
    if (part == 4) {
        int over = 0;
        double longest = 0.0;
        for (int round = 0; round < 3; ++round) {
            Quiet q(words, {});
            Kriya::EventChain score(q.tasks, "score");
            write_score(score, q.hand);
            bool ends = false;
            score.then([&ends] { ends = true; }).start();
            q.live(300.0, [&] { return ends; });
            over += ends && !q.hand.down;
            longest = std::max(longest, q.now);
        }
        want(over == 3, std::format("the score comes to its end each time, after {:.0f} s", longest));
    }
    std::cout.flush();
    std::_Exit(wrong);
}
