#include "MayaFlux/Vruta/Scheduler.hpp"
#include "score.hpp"
#include <fstream>
/** Plays the score into a file, with nothing heard. render VOICE.wav OUT.raw */
int main(int, char* argv[])
{
    std::ifstream in(argv[1], std::ios::binary);
    in.seekg(44);
    std::vector<int16_t> raw(48000 * 90);
    in.read(reinterpret_cast<char*>(raw.data()), raw.size() * 2);
    raw.resize(in.gcount() / 2);
    std::vector<double> voice(raw.begin(), raw.end());
    const double peak = std::ranges::max(voice, {}, [](double s) { return std::abs(s); });
    for (auto& s : voice)
        s *= 0.7 / std::abs(peak);
    const Words words(std::move(voice), 48000.0);
    get_random_engine().seed(7);
    auto tasks = std::make_shared<Vruta::TaskScheduler>(48000);
    Board on;
    on.words = &words;
    on.forgets();
    on.people.takes(words);
    on.connect = [&](int c) { tasks->add_task(std::make_shared<Vruta::SoundRoutine>(talk(Seat { on, c })), std::format("call {}", on.calls[c].number), true); };
    on.cut = [&](int c) { tasks->cancel_task(std::format("call {}", on.calls[c].number)); };
    Kriya::EventChain score(tasks, "score");
    write_score(score, on);
    bool over = false;
    score.then([&over] { over = true; });
    score.start();
    std::ofstream out(argv[2], std::ios::binary);
    std::vector<double> left(512), right;
    std::array<int, manners.calls> was {};
    double now = 0.0;
    for (; !over && now < 260.0; now += 512.0 / 48000.0) {
        tasks->process_token(Vruta::ProcessingToken::SAMPLE_ACCURATE, 512);
        on.people.speak(left, right);
        for (int c = 0; c < manners.calls; ++c) {
            const auto& call = on.calls[c];
            const int is = !call.taken ? 0 : call.talking ? 9
                                                          : 1 + call.tries;
            if (is != was[c])
                std::cout << std::format("{:6.1f} {} to {} {}\n", now, call.from, call.to, is == 0 ? "ends" : is == 9 ? "talk"
                                                                                                                      : std::format("try {}", is));
            was[c] = is;
        }
        for (int i = 0; i < 512; ++i)
            for (double s : { left[i], right[i] }) {
                const int16_t v = std::clamp(s, -1.0, 1.0) * 32000;
                out.write(reinterpret_cast<const char*>(&v), 2);
            }
    }
    std::cout << std::format("{} after {:.0f} s\n", over ? "over" : "WRONG not over", now);
    std::cout.flush();
    std::_Exit(!over);
}
