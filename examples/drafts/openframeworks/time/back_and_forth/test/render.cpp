#include "MayaFlux/Vruta/Scheduler.hpp"
#include "score.hpp"
#include "hear.hpp"
#include <fstream>
/** Plays the score into a file, with nothing heard. render VOICE.wav OUT.raw [DEAF: the sheet is not pushed] */
int main(int argc, char* argv[])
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
    Table on;
    on.words = &words;
    on.readers.air.takes(words);
    on.readers.stand_on(on.sheet);
    int number = 0;
    std::array<int, circle.count> tasks_of {};
    on.read = [&](int who, int phrase, int many) {
        tasks->cancel_task(std::format("reader {}", tasks_of[who]));
        tasks_of[who] = ++number;
        tasks->add_task(std::make_shared<Vruta::SoundRoutine>(reads(Turn { on.readers, who }, words, phrase, many)), std::format("reader {}", number), true);
    };
    on.stop = [&](int who) { tasks->cancel_task(std::format("reader {}", tasks_of[who])); };
    Kriya::EventChain score(tasks, "score");
    write_score(score, on);
    bool over = false;
    score.then([&over] { over = true; });
    score.start();
    std::ofstream out(argv[2], std::ios::binary);
    std::vector<double> left(400), right;
    double now = 0.0;
    for (int frame = 0; !over && now < 260.0; now += 400.0 / 48000.0, ++frame) {
        tasks->process_token(Vruta::ProcessingToken::SAMPLE_ACCURATE, 400);
        hear(on.readers.air, left, right);
        if (frame % 2 == 0) {
            if (argc > 3)
                for (auto& seen : on.readers.seen)
                    seen.loud = 0.0F;
            on.moment();
        }
        if (frame % 240 == 0) {
            std::string line = std::format("{:5.0f} home {:4.1f} ", now, on.sheet.home);
            for (int who = 0; who < circle.count; ++who)
                line += std::format("| {} {:5.2f} {:5.2f} ", on.readers.reads[who] ? "r" : ".", on.readers.places[who].opens.load(), on.readers.places[who].turns.load());
            std::cout << line << "\n";
        }
        for (int i = 0; i < 400; ++i)
            for (double s : { left[i], right[i] }) {
                const int16_t v = std::clamp(s, -1.0, 1.0) * 32000;
                out.write(reinterpret_cast<const char*>(&v), 2);
            }
    }
    float most = 0.0F;
    for (auto& m : on.sheet.moved)
        most = std::max(most, glm::length(m));
    std::cout << std::format("{} after {:.0f} s, the sheet is {:.3f} from flat\n", over ? "over" : "WRONG not over", now, most);
    std::cout.flush();
    std::_Exit(!over);
}
