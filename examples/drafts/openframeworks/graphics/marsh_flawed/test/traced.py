"""Turn a copy of "The flawed ones" into one body on its own that plays one breath three times, on three pipes: its own, one without the bulge, and a straight one.

Usage: traced.py <project folder>. The pipe, the breath, the skin and the light are left as they are. Everybody else is sent away and the ground is silent.
Written beside the program: body.mp4, body.wav, air.txt (for every picture: seconds, which take, how loud, and how hard the air swings at twelve places). BODY says which of them it is, SHORT films only the first breath.
"""

import sys
from pathlib import Path

path = Path(sys.argv[1]) / "src/user_project.hpp"
text = path.read_text()
for old, new in [
    ('#include "MayaFlux/MayaFlux.hpp"\n', '#include "MayaFlux/MayaFlux.hpp"\n\n#include <csignal>\n#include <unistd.h>\n'),
    ("    float tall = 0.62F; ///< How high your eyes are\n", "    float tall = 0.24F; ///< How high your eyes are\n"),
    ("    double rumble = 1.75; ///< How loud the ground is\n", "    double rumble = 0.0; ///< How loud the ground is\n"),
    ("    void invoke_perception(const Nexus::PerceptionContext& ctx) override\n    {\n", "    void invoke_perception(const Nexus::PerceptionContext& ctx) override\n    {\n        return;\n"),
    ('    schedule_task("score", perform(m, band));\n', """    static const int one = std::getenv("BODY") ? std::atoi(std::getenv("BODY")) : 3;
    static const bool brief = std::getenv("SHORT") != nullptr;
    static std::ofstream out("air.txt");
    for (int i = 0; i < marsh.bodies; ++i) {
        m.bodies[i]->at = i == one ? m.you.at + 0.36F * glm::normalize(glm::vec2(0.72F, -0.69F)) : glm::vec2(60.0F + i, -60.0F);
        m.bodies[i]->flaw = 1.0F;
    }
    schedule_metro(1.0 / 60.0, [&m, &band, window, frames = 0, seen = 0U, heard = 0U, own = *band.horns[Second].bore,
                                   pipes = std::vector<std::shared_ptr<DuctNetwork>> {}, zero = 0.0]() mutable {
        Horn& horn = band.horns[Second];
        constexpr int first = 90, each = 312;
        const int takes = brief ? 1 : 3;
        const double now = std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
        if (frames == 0) {
            pipes.push_back(horn.torn);
            for (int v = 1; v < 3; ++v) {
                Bore b = own;
                b.bulge = 0.0;
                b.dent = v == 1 ? b.dent : 0.0;
                pipes.push_back(b.build(0.03, 2.0 * b.even) | Audio[0]);
                horn.place(pipes.back());
            }
            horn.body = one;
        }
        const int at = frames - first, v = std::clamp(at / each, 0, takes - 1);
        if (at == 0) {
            seen = get_io_manager()->capture_window(window, "body.mp4", 60.0);
            heard = get_io_manager()->capture_output("body.wav");
            zero = now;
        }
        if (at >= 0 && at < takes * each) {
            if (at % each == 0) {
                horn.bore = own;
                horn.bore->bulge = v > 0 ? 0.0 : own.bulge;
                horn.bore->dent = v > 1 ? 0.0 : own.dent;
                horn.torn = pipes[v];
                m.bodies[one]->flaw = v > 1 ? 0.0F : 1.0F;
            }
            if (at % each == 18) {
                horn.take(split(4.3F, 1.0F), marsh.centre);
            }
            out << now - zero << ' ' << v << ' ' << horn.loud;
            for (float air : horn.air) out << ' ' << air;
            out << '\\n';
        }
        if (at == takes * each) {
            get_io_manager()->stop_video_capture(seen);
            get_io_manager()->stop_audio_capture(heard);
            out.close();
        }
        if (at == takes * each + 60) {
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
