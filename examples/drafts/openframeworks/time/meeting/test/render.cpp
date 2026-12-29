#include "MayaFlux/Vruta/Scheduler.hpp"
#include "score.hpp"
#include "hear.hpp"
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
    auto tasks = std::make_shared<Vruta::TaskScheduler>(48000);
    Rendezvous on;
    on.takes(words);
    double now = 0.0;
    on.live = [&](const Leg& leg) {
        tasks->add_task(std::make_shared<Vruta::SoundRoutine>(lives(on.voices, leg)), std::format("leg {}", leg.number), true);
        std::cout << std::format("{:6.1f} meets in {:4.1f} s on phrase {}, {} things to do, {:.1f} s in all, breaths of", now, leg.asked.seconds, leg.asked.phrase, leg.cues.size(), leg.ends);
        for (double misses : leg.misses)
            std::cout << std::format(" {:.0f}", 1000.0 * misses);
        std::cout << " ms\n";
    };
    on.stop = [&] { tasks->cancel_task(std::format("leg {}", on.number)); };
    Kriya::EventChain score(tasks, "score");
    write_score(score, on);
    bool over = false;
    score.then([&over] { over = true; });
    score.start();
    std::ofstream out(argv[2], std::ios::binary);
    std::vector<double> left(512), right;
    for (; !over && now < 260.0; now += 512.0 / 48000.0) {
        tasks->process_token(Vruta::ProcessingToken::SAMPLE_ACCURATE, 512);
        hear(on.voices.air, left, right);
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
