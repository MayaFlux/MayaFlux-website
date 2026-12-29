#include "MayaFlux/Vruta/Scheduler.hpp"
#include "score.hpp"
#include "hear.hpp"
#include <fstream>

/** The sheet and the voices without a screen or a sound, lived through as fast as they go. */
struct Quiet {
    Table on;
    std::shared_ptr<Vruta::TaskScheduler> tasks = std::make_shared<Vruta::TaskScheduler>(48000);
    std::array<int, circle.count> numbers {};
    std::vector<double> left = std::vector<double>(400), right;
    double now {}, loudest {};
    int number {}, frame {};
    bool pushes { true };

    explicit Quiet(const Words& words)
    {
        on.words = &words;
        on.readers.air.takes(words);
        on.readers.stand_on(on.sheet);
        on.stop = [this](int who) { tasks->cancel_task(std::format("reader {}", numbers[who])); };
        on.read = [this, &words](int who, int phrase, int many) {
            on.stop(who);
            numbers[who] = ++number;
            tasks->add_task(std::make_shared<Vruta::SoundRoutine>(reads(Turn { on.readers, who }, words, phrase, many)), std::format("reader {}", number), true);
        };
    }
    bool reading() const { return std::ranges::any_of(on.readers.reads, [](auto& r) { return r.load(); }); }
    void live(double seconds, std::function<bool()> until = [] { return false; }, std::function<void()> each = [] { })
    {
        for (const double end = now + seconds; now < end && !until(); now += 400.0 / 48000.0) {
            tasks->process_token(Vruta::ProcessingToken::SAMPLE_ACCURATE, 400);
            hear(on.readers.air, left, right);
            for (double s : left)
                loudest = std::max(loudest, std::abs(s));
            if (++frame % 2 == 0) {
                if (!pushes)
                    for (auto& seen : on.readers.seen)
                        seen.loud = 0.0F;
                on.moment();
                each();
            }
        }
    }
    float furthest() const
    {
        float most = 0.0F;
        for (auto& m : on.sheet.moved)
            most = std::isfinite(m.x + m.y) ? std::max(most, glm::length(m)) : 1e9F;
        return most;
    }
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

    if (part == 0) { // the sheet changes the reading, and the reading the sheet
        std::array<double, 2> lasts {};
        for (int pushes : { 0, 1 }) {
            Quiet q(words);
            q.pushes = pushes;
            q.on.home = 1.6F;
            q.on.read(2, 1, 3);
            q.live(0.1);
            q.live(120.0, [&] { return !q.reading(); });
            lasts[pushes] = q.now;
            if (!pushes)
                want(q.furthest() < 1e-4F, "a sheet that is not pushed stays flat");
        }
        want(lasts[1] > 1.25 * lasts[0], std::format("the same phrases last {:.1f} s on a flat sheet and {:.1f} s on one they fold", lasts[0], lasts[1]));
        std::array<double, 3> hand {};
        for (int way = 0; way < 3; ++way) { // nobody pushes, a hand opens the sheet or presses it together there
            Quiet q(words);
            q.pushes = false;
            q.on.home = 1.6F;
            q.on.read(2, 1, 3);
            q.live(120.0, [&] { return q.now > 0.2 && !q.reading(); }, [&] {
                if (way > 0)
                    q.on.sheet.push(circle.all[2].home, 0.5F, [&](glm::vec2 from) { return (way == 1 ? 9.0F : -9.0F) * from; });
            });
            hand[way] = q.now;
        }
        want(hand[1] > 1.3 * hand[0] && std::abs(hand[2] - hand[0]) > 1.0, std::format("a hand alone does it as well: {:.1f} s, drawn apart {:.1f} s, pressed together {:.1f} s", hand[0], hand[1], hand[2]));
    }
    if (part == 1) { // what one sings arrives at the others, at the near ones first
        Sheet sheet;
        std::array<double, circle.count> arrives {}, most {};
        for (int frame = 0; frame < 600; ++frame) {
            if (frame < 30)
                sheet.push(circle.all[0].home, 0.42F, [](glm::vec2 way) { return 6.0F * way + 4.0F * glm::vec2(-way.y, way.x); });
            sheet.move();
            for (int who = 1; who < circle.count; ++who) {
                const auto fold = sheet.at(circle.all[who].home);
                const double felt = glm::length(fold.moved);
                most[who] = std::max(most[who], felt);
                if (arrives[who] == 0.0 && felt > 0.004)
                    arrives[who] = frame / 60.0;
            }
        }
        want(arrives[2] > 0.0 && arrives[3] > arrives[2] + 0.3, std::format("a fold reaches the one beside it after {:.2f} s and the furthest after {:.2f} s", arrives[2], arrives[3]));
    }
    if (part == 2) { // whatever anybody does to it
        Quiet q(words);
        for (int who = 0; who < circle.count; ++who)
            q.on.read(who, who, 100);
        q.on.home = 0.1F;
        q.on.winds = 5.0F;
        float most = 0.0F;
        q.live(60.0, [] { return false; }, [&] {
            const glm::vec2 at { random(-1.7, 1.7), random(-1.0, 1.0) }, pull { random(-60.0, 60.0), random(-60.0, 60.0) };
            q.on.sheet.push(at, 0.38F, [pull](glm::vec2) { return pull; });
            most = std::max(most, q.furthest());
        });
        want(most < 2.0F && q.loudest < 1.0, std::format("a minute of tearing at it: nothing moved further than {:.2f}, loudest {:.2f}", most, q.loudest));
        for (int who = 0; who < circle.count; ++who)
            q.on.stop(who);
        q.on.winds = 0.0F;
        q.on.home = 2.0F;
        q.live(14.0);
        want(q.furthest() < 0.02F && !q.reading(), std::format("left alone it lies flat again, {:.4f} from it", q.furthest()));
    }
    if (part == 3) {
        int good = 0;
        for (int round = 0; round < 200; ++round) {
            Quiet q(words);
            const int who = round % circle.count;
            q.on.read(who, round, 3);
            q.on.readers.held = round % 7 == 0;
            q.live(random(0.05, 6.0));
            q.on.stop(who);
            q.live(0.02);
            const bool gone = !q.reading();
            q.live(1.1); // a held vowel fades
            q.loudest = 0.0;
            q.live(0.3);
            good += gone && q.loudest < 0.01;
        }
        want(good == 200, std::format("stopped at any moment, also while it is held, they stop at once and fade, {} of 200", good));
    }
    if (part == 4) {
        int over = 0;
        double shortest = 1e9, longest = 0.0;
        for (int round = 0; round < 4; ++round) {
            Quiet q(words);
            Kriya::EventChain score(q.tasks, "score");
            write_score(score, q.on);
            bool ends = false;
            score.then([&ends] { ends = true; }).start();
            q.live(300.0, [&] { return ends; });
            over += ends && !q.reading();
            shortest = std::min(shortest, q.now);
            longest = std::max(longest, q.now);
        }
        want(over == 4, std::format("the score comes to its end each time, after {:.0f} to {:.0f} s", shortest, longest));
    }
    std::cout.flush();
    std::_Exit(wrong);
}
