#include "user_project.hpp"

/**
 * Runs the real program, a few seconds in every tie, and says what came late: pictures, blocks of
 * sound, and what the listening itself costs. No film is made, since that would be measured too.
 */
struct Late {
    using Now = std::chrono::steady_clock;
    Now::time_point last;
    std::vector<double> gaps;
    void tick()
    {
        const auto now = Now::now();
        if (last != Now::time_point {} && gaps.size() < gaps.capacity()) {
            gaps.push_back(std::chrono::duration<double, std::milli>(now - last).count());
        }
        last = now;
    }
    void tell(const std::string& what, double due)
    {
        std::ranges::sort(gaps);
        const auto over = [&](double times) { return std::ranges::count_if(gaps, [=](double g) { return g > times * due; }); };
        std::cout << std::format("{:9} {:5}  due every {:5.2f} ms  middle {:5.2f}  worst {:6.2f}  over 1.5x {:3}  over 2.5x {:3}\n",
            what, gaps.size(), due, gaps[gaps.size() / 2], gaps.back(), over(1.5), over(2.5));
    }
};

int main()
{
    Config::set_project_root(MAYAFLUX_PROJECT_ROOT);
    if (const auto file = std::filesystem::path(MAYAFLUX_PROJECT_ROOT) / "mayaflux.json"; std::filesystem::exists(file)) {
        Config::load_config_from_file(file.string());
    }
    settings();
    Init();
    Start();
    compose();
    const auto window = get_window_manager().get_windows().front();

    auto& pictures = make_persistent<Late>();
    auto& blocks = make_persistent<Late>();
    pictures.gaps.reserve(100000);
    blocks.gaps.reserve(100000);
    const std::array keys { IO::Keys::N1, IO::Keys::N2, IO::Keys::N3, IO::Keys::N4, IO::Keys::N5, IO::Keys::N6 };
    schedule_metro(1.0 / 60.0, [&, window, frame = 0]() mutable {
        if (++frame > 180) {
            pictures.tick();
        }
        if (frame % 180 == 0 && frame / 180 < 7) {
            Core::WindowEvent press;
            press.type = Core::WindowEventType::KEY_PRESSED;
            press.data = Core::WindowEvent::KeyData { .key = int16_t(keys[(frame / 180 + 5) % 6]) };
            window->get_event_source().signal(press);
        }
        if (frame == 60 * 21) {
            Unblock();
        }
    }, "steady", Vruta::ProcessingToken::FRAME_ACCURATE);
    auto silent = vega.AudioBuffer() | Audio[0];
    attach_quick_process([&](const std::shared_ptr<Buffers::AudioBuffer>&) { blocks.tick(); }, silent);

    Await();
    pictures.tell("pictures", 1000.0 / 60.0);
    blocks.tell("blocks", 1000.0 * Config::get_buffer_size() / Config::get_sample_rate());

    Ear heard;
    Late listens;
    listens.gaps.reserve(2000);
    for (int i = 0; i < 1200; ++i) {
        std::array<double, crowd.voices> levels;
        std::ranges::generate(levels, [] { return get_uniform_random(0.0, 1.0); });
        const auto from = Late::Now::now();
        heard.hear(levels);
        listens.gaps.push_back(std::chrono::duration<double, std::milli>(Late::Now::now() - from).count());
    }
    std::ranges::sort(listens.gaps);
    std::cout << std::format("listening  middle {:.3f} ms  worst {:.2f} ms, once in twelve pictures {:.2f} ms\n",
        listens.gaps[600], listens.gaps.back(), listens.gaps[1160]);
    std::cout.flush();
    End();
}
