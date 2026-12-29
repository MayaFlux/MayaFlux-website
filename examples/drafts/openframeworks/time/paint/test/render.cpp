#include "MayaFlux/Vruta/Scheduler.hpp"
#include "hand.hpp"
#include "hear.hpp"
#include <fstream>
/** Paints the score into a file, with nothing heard. render VOICE.wav OUT.raw */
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
    Readers on;
    on.takes(words);
    Hand hand(on);
    for (int who = 0; who < painting.voices; ++who)
        tasks->add_task(std::make_shared<Vruta::SoundRoutine>(reads(on, who)), std::format("voice {}", who), true);
    Kriya::EventChain score(tasks, "score");
    write_score(score, hand);
    bool over = false;
    score.then([&over] { over = true; });
    score.start();
    std::ofstream out(argv[2], std::ios::binary);
    std::vector<double> left(400), right;
    double now = 0.0;
    bool made = false;
    for (int frame = 0; !over && now < 260.0; now += 400.0 / 48000.0, ++frame) {
        tasks->process_token(Vruta::ProcessingToken::SAMPLE_ACCURATE, 400);
        hear(on.air, left, right);
        if (frame % 2 == 0)
            hand.moment(1.0F / 60.0F);
        if (made != hand.makes.has_value()) {
            made = !made;
            int painted = 0;
            for (auto& line : on.canvas.said)
                painted += std::ranges::count_if(line, [](auto& s) { return s.painted.load(); });
            std::cout << std::format("{:6.1f} {} with voice {} at word {}, {} painted\n", now, made ? "paints" : "leaves", hand.who, hand.word, painted);
        }
        for (int i = 0; i < 400; ++i)
            for (double s : { left[i], right[i] }) {
                const int16_t v = std::clamp(s, -1.0, 1.0) * 32000;
                out.write(reinterpret_cast<const char*>(&v), 2);
            }
    }
    std::cout << std::format("{} after {:.0f} s\n", over ? "over" : "WRONG not over", now);
    std::cout.flush();
    std::_Exit(!over);
}
