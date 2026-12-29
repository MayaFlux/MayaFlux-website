#include "MayaFlux/Vruta/Scheduler.hpp"
#include "score.hpp"
#include "hear.hpp"
#include <fstream>

/** The switchboard without a screen or a sound, lived through as fast as it goes. */
struct Office {
    const Words& words;
    Board on; // before the tasks, since whoever is in a call at the end still leaves the board
    std::shared_ptr<Vruta::TaskScheduler> tasks = std::make_shared<Vruta::TaskScheduler>(48000);
    double now {};
    int twice {}, together {};

    explicit Office(const Words& said)
        : words(said)
    {
        on.words = &words;
        on.forgets();
        on.people.air.takes(words);
        on.connect = [this](int c) { tasks->add_task(std::make_shared<Vruta::SoundRoutine>(talk(Seat { on, c })), name(c), true); };
        on.cut = [this](int c) { tasks->cancel_task(name(c)); };
    }
    std::string name(int c) const { return std::format("call {}", on.calls[c].number); }
    void live(double seconds, std::function<bool()> until = [] { return false; })
    {
        for (const double end = now + seconds; now < end && !until(); now += 64.0 / 48000.0) {
            tasks->process_token(Vruta::ProcessingToken::SAMPLE_ACCURATE, 64);
            int talking = 0;
            for (auto& call : on.calls)
                talking += call.taken && call.talking;
            together = std::max(together, talking);
            for (int who = 0; who < room.count; ++who)
                twice += std::ranges::count_if(on.calls, [who](auto& c) { return c.taken && c.talking && (c.from == who || c.to == who); }) > 1;
        }
    }
    bool talks() const { return std::ranges::any_of(on.calls, [](auto& c) { return c.taken && c.talking; }); }
    bool empty() const { return on.busy() == 0 && std::ranges::all_of(on.with, [](auto& w) { return w == 0; }); }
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
    const auto random = [](double to) { return get_uniform_random(0.0, to); };

    if (part == 0) {
        Office o(words);
        dial(o.on, 0, 1);
        o.live(20.0, [&] { return o.talks(); });
        const double answered = o.now;
        o.live(60.0, [&] { return o.empty(); });
        want(answered < 5.0 && o.empty(), std::format("a call is answered after {:.1f} s and over after {:.1f}", answered, o.now));
        Office n(words);
        dial(n.on, 2, 4);
        int most = 0;
        while (!n.empty() && n.now < 90.0) {
            n.live(0.05);
            most = std::max(most, n.on.calls[0].tries.load());
        }
        want(n.empty() && most == manners.tries - 1 && !n.together, std::format("nobody answers: {} tries, and it gives up after {:.0f} s", most + 1, n.now));
        n.on.relents = true;
        dial(n.on, 2, 4);
        n.live(20.0, [&] { return n.talks(); });
        want(n.talks(), "unless they relent");
    }
    if (part == 1) {
        int good = 0, gone = 0, goes_on = 0, cut = 0;
        for (int round = 0; round < 300; ++round) {
            Office o(words);
            const int a = round % 4, b = (a + 1 + round / 4 % 3) % 4;
            dial(o.on, a, b);
            o.live(random(16.0));
            const bool was = o.talks();
            const int at = o.on.left_at(a, b);
            if (const int c = call_between(o.on, a, b); c >= 0)
                o.on.cut(c);
            o.live(0.004);
            good += o.empty();
            std::vector<double> left(960), right; // 20 ms
            hear(o.on.people.air, left, right);
            hear(o.on.people.air, left, right);
            gone += !was || std::abs(std::ranges::max(left, {}, [](double s) { return std::abs(s); })) < 0.5;
            if (was && at >= 0) {
                ++cut;
                dial(o.on, b, a);
                o.live(20.0, [&] { return o.talks(); });
                o.live(0.3);
                const int then = o.on.left_at(a, b);
                goes_on += then == (at + 1) % std::ssize(words.all) || then == (at + 2) % std::ssize(words.all);
            }
        }
        want(good == 300, std::format("cut at any moment, both are free within 4 ms, {} of 300", good));
        want(goes_on == cut && cut > 100, std::format("connected again, they go on where they were cut off, {} of {}", goes_on, cut));
    }
    if (part == 2) {
        int one = 0, all = 0;
        for (int round = 0; round < 60; ++round) {
            Office m(words);
            all_ask(m.on, round % 4);
            m.live(200.0, [&] { return m.empty(); });
            all += m.empty() && m.twice == 0;
        }
        for (int round = 0; round < 600; ++round) {
            Office o(words);
            asks_all(o.on, round % 4);
            o.live(20.0, [&] { return o.talks(); });
            o.live(0.01);
            one += o.on.busy() == 1 && o.twice == 0;
        }
        want(one == 600, std::format("one asks everybody: one answers and the rest are let go, {} of 600", one));
        want(all == 60, std::format("everybody asks one: nobody talks twice and nobody waits for ever, {} of 60", all));
    }
    if (part == 3) {
        Office o(words);
        int most = 0;
        for (int i = 0; i < 3000; ++i) { // somebody who cannot leave the threads alone
            const int what = random(10.0), a = random(5.0), b = (a + 1 + int(random(4.0))) % 5;
            if (what < 6 && call_between(o.on, a, b) < 0)
                dial(o.on, a, b);
            else if (what == 6)
                asks_all(o.on, a);
            else if (what == 7)
                all_ask(o.on, a);
            else if (what == 8)
                cut_all(o.on);
            else
                o.on.cut(int(random(manners.calls)));
            o.live(random(0.2));
            most = std::max(most, o.on.busy());
        }
        cut_all(o.on);
        o.live(0.01);
        want(o.empty() && o.twice == 0, std::format("three thousand hasty hands, {} calls at most, and nothing is left behind", most));
    }
    if (part == 4) {
        int over = 0;
        double shortest = 1e9, longest = 0.0;
        for (int round = 0; round < 6; ++round) {
            Office o(words);
            Kriya::EventChain score(o.tasks, "score");
            write_score(score, o.on);
            bool ends = false;
            score.then([&ends] { ends = true; }).start();
            o.live(400.0, [&] { return ends; });
            over += ends && o.empty() && o.twice == 0;
            shortest = std::min(shortest, o.now);
            longest = std::max(longest, o.now);
        }
        want(over == 6, std::format("the score comes to its end each time, after {:.0f} to {:.0f} s", shortest, longest));
    }
    std::cout.flush();
    std::_Exit(wrong);
}
