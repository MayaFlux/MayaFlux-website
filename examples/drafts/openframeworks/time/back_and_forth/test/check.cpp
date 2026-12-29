#include "fold.hpp"
#include "MayaFlux/Vruta/Scheduler.hpp"

/** Lives through a minute of each tie without a screen or a sound, and lets the ear judge it. */
struct Said { double at; int who, number; };

int main(int argc, char* argv[])
{
    constexpr uint64_t rate = 48000;
    int wrong = 0;
    const auto want = [&wrong](bool ok, const std::string& what) {
        std::cout << (ok ? "ok    " : "WRONG ") << what << "\n";
        wrong += !ok;
    };
    const std::array names { "none", "together", "hand on", "first wins", "overtaken", "nested" };
    const int only = argc > 1 ? std::atoi(argv[1]) : -1;
    for (int tie = 0; tie < 6; ++tie) {
        if (only >= 0 && tie != only) continue;
        auto tasks = std::make_shared<Vruta::TaskScheduler>(rate);
        Count count;
        Ear heard;
        Fold felt;
        double widest_felt = 0.0; std::array<double, 2> moved {}; std::array<double, crowd.voices> last {};
        std::vector<Said> said;
        std::array<double, crowd.voices> until {};
        double now = 0.0;
        int cut = 0;
        count.say = [&](int who, int number) { said.push_back({ now, who, number + 1 }); until[who] = now + 0.38 * count.stretch[who]; };
        count.hush = [&](int who) { cut += until[who] > now; until[who] = now; };
        for (int i = 0; i < crowd.voices; ++i) {
            tasks->add_task(std::make_shared<Vruta::SoundRoutine>(counts(count, i)), std::format("v{}", i), true);
        }
        for (int frame = 0; frame < 60 * 100; ++frame) {
            if (frame == 60 * 8) { // in the middle of it
                count.wanted = Ties(tie);
            }
            for (int block = 0; block < 800; block += 32) {
                tasks->process_token(Vruta::ProcessingToken::SAMPLE_ACCURATE, 32);
                now += 32.0 / rate;
            }
            std::array<double, crowd.voices> levels {};
            for (int i = 0; i < crowd.voices; ++i) {
                levels[i] = until[i] > now ? 0.8 : 0.0;
            }
            heard.hear(levels);
            felt.feel(heard);
            for (int i = 0; i < crowd.voices; ++i) {
                count.stretch[i] = felt.stretch(i);
                widest_felt = std::max(widest_felt, std::abs(felt.all[i].felt));
                if (frame > 60 * 20) moved[frame > 60 * 60] += std::abs(felt.all[i].felt - last[i]) / 5.0 / 40.0;
                last[i] = felt.all[i].felt;
            }
        }
        std::cout << "\n" << names[tie] << ": ";
        for (const auto& s : said) {
            if (s.at > 26.0 && s.at < 34.0) std::cout << char('a' + s.who) << s.number << " ";
        }
        std::cout << "\n   together " << heard.together << "  behind/sure";
        for (const auto& v : heard.voices) std::cout << "  " << v.behind << "/" << v.sure;
        std::cout << "  cut " << cut << "\n";
        std::cout << std::format("   felt at most {:.2f}, moves {:.2f} a second early and {:.2f} late, now", widest_felt, moved[0], moved[1]);
        for (int i = 0; i < 5; ++i) std::cout << std::format(" {:.2f}", felt.stretch(i));
        std::cout << "\n";
        want(said.size() > 100, "keeps going");
        want(widest_felt < 6.0, "does not run away");
        want(moved[1] > 0.1 && moved[1] > 0.3 * moved[0], "does not come to rest");

        std::vector<Said> late;
        std::ranges::copy_if(said, std::back_inserter(late), [](auto& s) { return s.at > 22.0; });
        if (tie == 1) {
            double widest = 0.0;
            bool same = true;
            for (size_t i = 0; i + 5 <= late.size(); ++i) {
                if (i > 0 && late[i].at - late[i - 1].at < 0.05) continue;
                widest = std::max(widest, late[i + 4].at - late[i].at);
                for (int k = 1; k < 5; ++k) same = same && late[i + k].number == late[i].number;
            }
            want(same && widest < 0.002, std::format("five say one number within {:.2f} ms", 1000.0 * widest));
        }
        if (tie == 2) {
            bool order = true;
            for (size_t i = 1; i < late.size(); ++i) {
                order = order && late[i].who == (late[i - 1].who + 1) % 5 && late[i].number == late[i - 1].number % 10 + 1;
            }
            want(order, "one after the other, no number lost");
        }
        if (tie == 3) want(cut > 0, "somebody is cut off in the middle of a word");
        if (tie == 5) want(std::ranges::any_of(late, [](auto& s) { return s.who >= 2; }), "the three are heard");
        tasks->terminate_all_tasks();
    }
    std::cout << "\n" << wrong << " wrong\n";
    std::cout.flush();
    std::_Exit(wrong); // the engine that seconds_to_samples makes was never started, and does not end well
}
