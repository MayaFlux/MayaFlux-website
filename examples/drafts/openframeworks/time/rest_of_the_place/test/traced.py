"""Turn a copy of "The rest of the place" into one that films half a minute and logs when each of its parts runs.

Usage: traced.py <project folder>. Fourteen seconds in, a moment that has been is put in place of the present, as a hand does.
"""

import sys
from pathlib import Path

src = Path(sys.argv[1]) / "src"


def swap(name, pairs):
    path = src / name
    text = path.read_text()
    for old, new in pairs:
        if text.count(old) != 1:
            sys.exit(f"traced.py: {name} no longer holds exactly one of: {old[:70]!r}")
        text = text.replace(old, new)
    path.write_text(text)


swap("world.hpp", [("#pragma once\n", """#pragma once

/** When each part ran, in seconds of this machine, from any thread. */
struct Trace {
    enum What : uint8_t { STRING, AHEAD, PICTURE, STONE_LEFT, STONE_RIGHT, CELLS, STAND_BY, KINDS };
    struct Run {
        What what {};
        double from {}, to {};
    };
    std::array<Run, 65536> runs {};
    std::atomic<size_t> count {};
    std::atomic<uint64_t> steps {}; ///< of the string, which are too many to keep one by one

    [[nodiscard]] static double now()
    {
        return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
    }

    void add(What what, double from, double to)
    {
        if (const size_t next = count++; next < runs.size()) {
            runs[next] = { what, from, to };
        }
    }
};
inline Trace trace;
""")])
swap("ground.hpp", [
    ("        times = std::min(times + 1, easel.clear);\n", "        const double began = Trace::now();\n        times = std::min(times + 1, easel.clear);\n"),
    ("        measure();\n        shows.publish(canvas);\n", "        measure();\n        shows.publish(canvas);\n        trace.add(right ? Trace::STONE_RIGHT : Trace::STONE_LEFT, began, Trace::now());\n"),
    ("    explicit Painter(uint32_t seed)\n        : chance(", "    bool right {};\n\n    explicit Painter(uint32_t seed)\n        : right(seed == 12)\n        , chance("),
    ("    void grow()\n    {\n", "    void grow()\n    {\n        const double began = Trace::now();\n"),
    ("        alive.publish(now);\n", "        alive.publish(now);\n        trace.add(Trace::CELLS, began, Trace::now());\n"),
])
swap("scene.hpp", [
    ("            const glm::vec2 stamp = scene.stamp, rub = scene.rub;\n", "            ++trace.steps;\n            const glm::vec2 stamp = scene.stamp, rub = scene.rub;\n"),
    ("        co_await SteadyDelay { 0.1 };\n", "        co_await SteadyDelay { 0.1 };\n        const double began = Trace::now();\n"),
    ("        scene.sight.publish(std::move(sight));\n", "        scene.sight.publish(std::move(sight));\n        trace.add(Trace::AHEAD, began, Trace::now());\n"),
    ("inline void take_over(Scene& scene)\n{\n", "inline void take_over(Scene& scene)\n{\n    const double began = Trace::now();\n"),
    ("    put(scene, next);\n    ++scene.replaced;\n", "    put(scene, next);\n    ++scene.replaced;\n    trace.add(Trace::STAND_BY, began, Trace::now());\n"),
])
swap("user_project.hpp", [
    ('#include "stage.hpp"\n', '#include "stage.hpp"\n\n#include <csignal>\n#include <unistd.h>\n') if '#include "stage.hpp"\n' in (src / "user_project.hpp").read_text() else ("#pragma once\n", "#pragma once\n\n#include <csignal>\n#include <unistd.h>\n"),
    ("        life.picture, [&] { stage.picture(scene); }, \"picture\",\n", "        life.picture, [&, window] {\n            const double began = Trace::now();\n            stage.picture(scene);\n            trace.add(Trace::PICTURE, began, Trace::now());\n            film(window, scene);\n        }, \"picture\",\n"),
    ("void settings() { }\n", """void settings() { }

inline void film(const std::shared_ptr<Core::Window>& window, Scene& scene)
{
    static uint32_t frames {}, seen {}, heard {};
    static double zero {};
    static uint64_t steps {};
    static std::ofstream each;
    ++frames;
    if (frames == 4 * 60) { // it has settled
        seen = get_io_manager()->capture_window(window, "place.mp4", 60.0);
        heard = get_io_manager()->capture_output("place.wav");
        zero = Trace::now();
        steps = trace.steps;
        each.open("steps.txt");
    }
    if (zero > 0.0 && each.is_open()) {
        each << std::format("{:.4f} {}\\n", Trace::now() - zero, trace.steps - steps);
    }
    if (frames == 18 * 60) {
        go_back(scene);
    }
    if (frames == 34 * 60) {
        get_io_manager()->stop_video_capture(seen);
        get_io_manager()->stop_audio_capture(heard);
        each.close();
        std::ofstream out("runs.txt");
        for (size_t i = 0; i < std::min(trace.count.load(), trace.runs.size()); ++i) {
            const auto& run = trace.runs[i];
            out << std::format("{} {:.5f} {:.5f}\\n", int { run.what }, run.from - zero, run.to - zero);
        }
    }
    if (frames == 36 * 60) {
        kill(getpid(), SIGINT);
    }
}
"""),
])
