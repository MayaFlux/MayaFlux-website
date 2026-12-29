#include "MayaFlux/Vruta/Scheduler.hpp"
#include "score.hpp"
#include "hear.hpp"
#include <fstream>

/** The meetings without a screen or a sound, lived through as fast as they go. */
struct Quiet {
    Rendezvous on;
    std::shared_ptr<Vruta::TaskScheduler> tasks = std::make_shared<Vruta::TaskScheduler>(48000);
    std::vector<double> left = std::vector<double>(64), right;
    double now {}, loudest {};
    explicit Quiet(const Words& words)
    {
        on.takes(words);
        on.live = [this](const Leg& leg) { tasks->add_task(std::make_shared<Vruta::SoundRoutine>(lives(on.voices, leg)), std::format("leg {}", leg.number), true); };
        on.stop = [this] { tasks->cancel_task(std::format("leg {}", on.number)); };
    }
    void live(double seconds, std::function<bool()> until = [] { return false; })
    {
        for (const double end = now + seconds; now < end && !until(); now += 64.0 / 48000.0) {
            tasks->process_token(Vruta::ProcessingToken::SAMPLE_ACCURATE, 64);
            hear(on.voices.air, left, right);
            for (double s : left)
                loudest = std::max(loudest, std::abs(s));
        }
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
    const auto walk = [&](int who, int at) { return Walk { .words = &words, .who = who, .at = at, .chance = Kinesis::Stochastic::Stochastic(Kinesis::Stochastic::Algorithm::UNIFORM, 31 * at + who) }; };

    if (part == 0) { // what is looked at ahead is what happens
        int same = 0;
        for (int round = 0; round < 500; ++round) {
            Walk goes = walk(round % 5, round);
            for (int i = 0; i < round % 9; ++i)
                goes.next();
            Walk ahead = goes;
            bool all = true;
            for (int i = 0; i < 50; ++i) {
                const Step one = ahead.next(), other = goes.next();
                all = all && one.at == other.at && one.syllable == other.syllable && one.does == other.does && one.lasts == other.lasts;
            }
            same += all;
        }
        want(same == 500, std::format("a copy that is run ahead does what they do later, {} of 500", same));
        for (int tries : { 1, 20, meeting.tries }) {
            double worst = 0.0, mean = 0.0;
            for (int round = 0; round < 300; ++round) {
                const double misses = find_way(walk(round % 5, round), 10 + round % 80, random(2.0, 20.0), tries).misses;
                worst = std::max(worst, misses);
                mean += misses / 300.0;
            }
            std::cout << std::format("      of {:3} futures the best is {:5.1f} ms early, at worst {:.0f}\n", tries, 1000 * mean, 1000 * worst);
            if (tries == meeting.tries)
                want(mean < 0.008 && worst < 0.06, "with all of them it is no more than a breath");
        }
    }
    if (part == 1) { // all at the same sample, wherever and whenever
        int together = 0, all = 0, inside = 0;
        for (int round = 0; round < 300; ++round) {
            std::array<Walk, crowd.count> walks;
            for (int who = 0; who < crowd.count; ++who)
                walks[who] = walk(who, round + 7 * who);
            const double seconds = random(0.6, 20.0);
            const Leg leg = plan(walks, { random(-1.5, 1.5), random(-0.8, 0.8) }, { .where = { random(-1.5, 1.5), random(-0.8, 0.8) }, .seconds = seconds, .phrase = round, .rests = random(0.0, 5.0) }, round + 1);
            std::set<uint64_t> when;
            const int word = words.phrases[round % words.phrases.size()].first;
            for (auto& cue : leg.cues)
                if (cue.holds == &words.all[word] && std::abs(cue.at - seconds) < 0.2)
                    when.insert(seconds_to_samples(cue.at));
            together += when.size() == 1 && *when.begin() == seconds_to_samples(seconds);
            bool fits = true;
            for (int who = 0; who < crowd.count; ++who) {
                const auto end = leg.place(who, seconds);
                fits = fits && glm::distance(end, leg.asked.where) < 0.01F;
                for (auto& sample : leg.paths[who])
                    fits = fits && std::isfinite(sample.x + sample.y + sample.z);
            }
            inside += fits;
            ++all;
        }
        want(together == all, std::format("all five are on the vowel at the same sample, {} of {}", together, all));
        want(inside == all, "and every path ends where it was asked to");
    }
    if (part == 2) { // somebody who changes their mind all the time
        Quiet q(words);
        int late = 0, met = 0;
        double longest = 0.0;
        for (int i = 0; i < 400; ++i) {
            const auto begun = std::chrono::steady_clock::now();
            const double seconds = random(0.6, 9.0);
            q.on.meet({ .where = { random(-1.6, 1.6), random(-0.9, 0.9) }, .seconds = seconds, .phrase = i });
            longest = std::max(longest, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - begun).count());
            const double asked = q.now;
            if (i % 5 == 0) {
                q.live(20.0, [&] { return q.on.voices.met == q.on.number; });
                ++met;
                late += std::abs(q.now - asked - seconds) > 0.004;
            } else {
                q.live(random(0.0, 1.5));
            }
        }
        want(late == 0, std::format("asked {} times, often before they were there: {} of {} meetings late", 400, late, met));
        want(longest < 16.0, std::format("the longest search took {:.1f} ms", longest));
        want(q.loudest < 0.95, std::format("loudest {:.2f}", q.loudest));
        q.on.voices.held = true;
        q.on.meet({ .where = { 0.0F, 0.0F }, .seconds = 1.0, .phrase = 1 });
        q.live(25.0);
        const bool stays = !q.on.done();
        q.on.voices.held = false;
        q.live(2.0);
        want(stays && q.on.done(), "held they stay on the word, and let go they are done");
    }
    if (part == 3) {
        int over = 0;
        double longest = 0.0;
        for (int round = 0; round < 3; ++round) {
            Quiet q(words);
            Kriya::EventChain score(q.tasks, "score");
            write_score(score, q.on);
            bool ends = false;
            score.then([&ends] { ends = true; }).start();
            q.live(300.0, [&] { return ends; });
            over += ends && q.on.number == 9;
            longest = std::max(longest, q.now);
        }
        want(over == 3, std::format("the score comes to its end each time, after {:.0f} s", longest));
    }
    std::cout.flush();
    std::_Exit(wrong);
}
