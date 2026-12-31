"""Turn a copy of "It tears" into one that films a scripted hand and logs what each ear listens to.

Usage: traced.py <project folder>. The sheet itself is left as it is: its numbers are only written down.
Written beside the program: sheet.mp4, speeds.f32 (14 numbers a sample: seven places of the left ear, seven of the right), heights.txt (sample, 14 heights), tears.txt (sample, column, row), pictures.txt (the sample each picture shows). Samples are counted from the first picture filmed.
"""

import sys
from pathlib import Path

path = Path(sys.argv[1]) / "src/user_project.hpp"
text = path.read_text()
for old, new in [
    ('#include "MayaFlux/MayaFlux.hpp"\n', """#include "MayaFlux/MayaFlux.hpp"

#include <csignal>
#include <unistd.h>

struct Trace {
    std::vector<float> speeds;
    std::vector<std::array<float, 15>> heights;
    std::vector<std::array<int, 3>> tears;
    std::atomic<int> sample {};
    std::atomic<bool> on {};
    int from {};

    Trace()
    {
        speeds.reserve(size_t(14 * 48000 * 40));
        heights.reserve(8000);
        tears.reserve(4000);
    }
};
inline Trace trace;
"""),
    ("                    threads[i] = 0.0F;\n", "                    threads[i] = 0.0F;\n                    trace.tears.push_back({ trace.sample, x, y });\n"),
    ("                sum += (p % 2 ? -900.0 : 900.0) * speed[i];\n", "                sum += (p % 2 ? -900.0 : 900.0) * speed[i];\n                if (trace.speeds.size() < trace.speeds.capacity()) {\n                    trace.speeds.push_back(speed[i]);\n                }\n                ears[ear * 7 + p] = height[i];\n"),
    ("    std::atomic<int> shown { 0 };\n", "    std::atomic<int> shown { 0 };\n    std::array<float, 14> ears {};\n"),
    ("            listen();\n        }\n        show();\n", """            listen();
            ++trace.sample;
        }
        std::array<float, 15> now { float(trace.sample) };
        std::ranges::copy(ears, now.begin() + 1);
        trace.heights.push_back(now);
        show();
"""),
    ("        [&hand](double, double) { hand.holds = false; });\n", """        [&hand](double, double) { hand.holds = false; });

    schedule_metro(1.0 / 60.0, [&hand, window, frames = 0, seen = 0U, pictures = std::vector<int> {}]() mutable {
        constexpr int first = 180, count = 60 * 21;
        const float t = (frames - first) / 60.0F;
        struct Act { float from, to; glm::vec2 a, b; };
        constexpr std::array acts { Act { 3.0F, 6.6F, { 0.35F, 0.42F }, { 0.6F, 0.45F } },
            Act { 8.6F, 11.8F, { 0.6F, 0.72F }, { 0.75F, 0.68F } }, Act { 13.6F, 16.8F, { 0.4F, 0.2F }, { 0.65F, 0.24F } } };
        bool holds = false;
        for (const auto& act : acts) {
            if (t > act.from && t < act.to) {
                const auto at = glm::mix(act.a, act.b, glm::smoothstep(0.0F, 1.0F, (t - act.from) / (act.to - act.from)));
                hand.x = cloth.wide * at.x;
                hand.y = cloth.tall * at.y;
                holds = true;
            }
        }
        hand.holds = holds;
        if (frames == first) {
            seen = get_io_manager()->capture_window(window, "sheet.mp4", 60.0);
        }
        if (frames >= first && frames < first + count) {
            pictures.push_back(trace.sample);
        }
        if (frames == first + count) {
            get_io_manager()->stop_video_capture(seen);
            const int zero = pictures[0], end = trace.sample;
            std::ofstream shown("pictures.txt"), high("heights.txt"), torn("tears.txt"), speeds("speeds.f32", std::ios::binary);
            for (int one : pictures) shown << one - zero << '\\n';
            for (size_t i = 0; i < trace.heights.size() && trace.heights[i][0] < end; ++i) {
                high << int(trace.heights[i][0]) - zero;
                for (int k = 1; k < 15; ++k) high << ' ' << trace.heights[i][k];
                high << '\\n';
            }
            for (size_t i = 0; i < trace.tears.size() && trace.tears[i][0] < end; ++i) torn << trace.tears[i][0] - zero << ' ' << trace.tears[i][1] << ' ' << trace.tears[i][2] << '\\n';
            // From two seconds before the film, so that what settles has settled
            speeds.write(reinterpret_cast<const char*>(&trace.speeds[size_t(zero - 96000) * 14]), std::streamsize(end - zero + 96000) * 14 * sizeof(float));
        }
        if (frames == first + count + 90) {
            kill(getpid(), SIGINT);
        }
        ++frames;
    }, "film", Vruta::ProcessingToken::FRAME_ACCURATE);
"""),
]:
    if text.count(old) != 1:
        sys.exit(f"traced.py: no longer holds exactly one of: {old[:70]!r}")
    text = text.replace(old, new)
path.write_text(text)
