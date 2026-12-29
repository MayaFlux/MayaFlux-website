#include "MayaFlux/Vruta/Scheduler.hpp"
#include "song.hpp"
#include <fstream>
/** Sings a recording into a file, with nothing playing. render VOICE.wav OUT.raw SECONDS [HOLD_FROM HOLD_TO] */
int main(int argc, char* argv[])
{
    std::ifstream in(argv[1], std::ios::binary);
    in.seekg(44);
    std::vector<int16_t> raw(48000 * 90);
    in.read(reinterpret_cast<char*>(raw.data()), raw.size() * 2);
    raw.resize(in.gcount() / 2);
    std::vector<double> voice(raw.begin(), raw.end());
    for (auto& s : voice)
        s /= 32768.0;
    const auto begun = std::chrono::steady_clock::now();
    const Words words(voice, 48000.0);
    std::cout << std::format("{} syllables in {} phrases, found in {:.2f} s\n", words.all.size(), words.phrases.size(), std::chrono::duration<double>(std::chrono::steady_clock::now() - begun).count());
    for (int p = 0; p < std::ssize(words.phrases); ++p) {
        const auto [a, b] = words.phrases[p];
        std::cout << std::format("  phrase {} way {} from {:.2f}: {} syllables, {:.0f} Hz\n", p, int(way_of(words, p)), words.all[a].from / 48000.0, b - a + 1, words.all[a].pitch);
    }
    get_random_engine().seed(std::getenv("SEED") ? std::atoi(std::getenv("SEED")) : 7);
    if (std::getenv("LIST"))
        for (const auto& y : words.all)
            std::cout << std::format("Y {} {} {} {} {:.3f} {} {}\n", y.from, y.opens, y.closes, y.to, y.pitch, y.turns.size(), y.last);
    auto tasks = std::make_shared<Vruta::TaskScheduler>(48000);
    Choir choir;
    std::vector<double> left(512), right(512);
    const auto sing = [&] { choir.air.network->process_batch(512); std::ranges::copy(*choir.air.network->get_output_block(0), left.begin()); std::ranges::copy(*choir.air.network->get_output_block(1), right.begin()); };
    choir.takes(words);
    for (int me = 0; me < voices.count; ++me)
        tasks->add_task(std::make_shared<Vruta::SoundRoutine>(sings(choir, me, words)), std::format("singer {}", me), true);
    if (argc == 4 && std::string(argv[3]) == "swap") { // another recording at any moment, a short one after a long one
        const Words brief(std::vector<double>(voice.begin() + 300000, voice.begin() + 420000), 48000.0);
                double loudest = 0.0, jump = 0.0, last = 0.0;
        for (int round = 0; round < 300; ++round) {
            const auto& next = round % 2 == 0 ? brief : words;
            const auto live = [&](double t) { for (; t > 0; t -= 512.0 / 48000.0) { tasks->process_token(Vruta::ProcessingToken::SAMPLE_ACCURATE, 512); sing(); for (double s : left) { loudest = std::max(loudest, std::abs(s)); jump = std::max(jump, std::abs(s - last)); last = s; } } };
            live(get_uniform_random(0.0, 6.0));
            for (int me = 0; me < voices.count; ++me)
                tasks->cancel_task(std::format("singer {}", me));
            live(0.03);
            choir.hush();
            live(1.2);
            double left_over = 0.0;
            for (double s : left)
                left_over = std::max(left_over, std::abs(s));
            if (left_over > 0.004) {
                std::cout << "WRONG still sounds " << left_over << "\n";
                std::cout.flush();
                std::_Exit(1);
            }
            choir.takes(next);
            for (int me = 0; me < voices.count; ++me)
                tasks->add_task(std::make_shared<Vruta::SoundRoutine>(sings(choir, me, next)), std::format("singer {}", me), true);
        }
        std::cout << std::format("ok    300 swaps, loudest {:.2f}, largest step {:.3f}\n", loudest, jump);
        std::cout.flush();
        std::_Exit(0);
    }
    const double seconds = std::atof(argv[3]), from = argc > 5 ? std::atof(argv[4]) : 1e9, to = argc > 5 ? std::atof(argv[5]) : 1e9;
    std::ofstream out(argv[2], std::ios::binary);
        double busy = 0.0;
    int last = -1;
    for (double now = 0.0; now < seconds; now += 512.0 / 48000.0) {
        choir.held = now > from && now < to;
        choir.opens = choir.held ? 1.0 : 0.0;
        const auto start = std::chrono::steady_clock::now();
        tasks->process_token(Vruta::ProcessingToken::SAMPLE_ACCURATE, 512);
        sing();
        busy += std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
        for (int i = 0; i < 512; ++i)
            for (double s : { left[i], right[i] }) {
                const int16_t v = std::clamp(s, -1.0, 1.0) * 32000;
                out.write(reinterpret_cast<const char*>(&v), 2);
            }
        const int step = std::ranges::min(choir.at);
        if (step < last)
            break;
        last = step;
    }
    std::cout << std::format("steps {}, {:.1f} % of the time it lasts was needed to sing it\n", last, 100.0 * busy / seconds);
    std::cout.flush();
    std::_Exit(0);
}
