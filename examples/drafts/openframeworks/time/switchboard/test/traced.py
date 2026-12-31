"""Turn a copy of the switchboard into one that films a short scene and logs where every call is in talk().

Usage: traced.py <project folder>. The lines logged are those of the published calls.hpp.
"""

import re
import sys
from pathlib import Path

src = Path(sys.argv[1]) / "src"


def swap(path, pairs):
    text = path.read_text()
    for old, new in pairs:
        if text.count(old) != 1:
            sys.exit(f"traced.py: {path.name} no longer holds exactly one of: {old[:70]!r}")
        text = text.replace(old, new)
    path.write_text(text)


lines = (src / "calls.hpp").read_text().split("\n")
first = next(i for i, line in enumerate(lines) if "SoundRoutine talk(Seat given)" in line)
last = next(i for i, line in enumerate(lines) if i > first and line == "}")
goes = next(i for i, line in enumerate(lines) if "~Seat()" in line)
out = []
for i, line in enumerate(lines):
    if first < i < last and re.match(r"\s+co_await wait\(", line):
        out.append(f"{re.match(' *', line)[0]}reached(mine, {i + 1});")
    out.append(line)
(src / "calls.hpp").write_text("\n".join(out))

swap(src / "calls.hpp", [
    ("/** @brief Who is talking to whom, and how far they have got. */", """/** @brief Every place a call reached, by the count of the sound. */
struct Trace {
    struct Place {
        uint64_t at {};
        int number {}, from {}, to {}, line {};
    };
    std::array<Place, 8192> places {};
    std::atomic<size_t> count {};

    void add(int number, int from, int to, int line)
    {
        if (const size_t next = count++; next < places.size()) {
            places[next] = { get_scheduler()->current_units(), number, from, to, line };
        }
    }
};
inline Trace trace;

/** @brief Who is talking to whom, and how far they have got. */"""),
    ("/**\n * @brief A place in a call.", "inline void reached(const Board::Call& call, int line) { trace.add(call.number, call.from, call.to, line); }\n\n/**\n * @brief A place in a call."),
    ("            auto& mine = on->calls[call];\n            mine.taken = false;", f"            auto& mine = on->calls[call];\n            reached(mine, said_goodbye ? {goes + 1} : -{goes + 1});\n            mine.taken = false;"),
])

score = (src / "score.hpp").read_text()
a, b = score.index("    // Two who are near to each other."), score.rindex("}")
score = score[:a] + """    // One who does not answer. Under the waiting two others, who are cut off and go on.
    score.wait(2.0).then(call(2, 4)).wait(4.5).then(call(1, 3)).when(talk(1, 3), {});
    score.wait(3.4).then(cut(1, 3)).wait(2.8).then(call(3, 1)).when(talk(1, 3), {});
    score.when(nobody, {}).wait(2.0).then([&on] { on.done = true; });
""" + score[b:]
(src / "score.hpp").write_text(score)
swap(src / "calls.hpp", [("    std::function<void(int call)> connect;", "    std::atomic<bool> done { false };\n    std::function<void(int call)> connect;")])

swap(src / "user_project.hpp", [
    ('#include "score.hpp"\n', '#include "score.hpp"\n\n#include <csignal>\n#include <unistd.h>\n'),
    ("    input.enabled = true;\n    input.channels = 1;\n", "    input.enabled = false;\n"),
    ("    score.forever();\n", ""),
    ("            picture.show(office.on, office.hand);\n", """            picture.show(office.on, office.hand);
            film(window, office.on);
"""),
    ("            } else if (office.quiet >= touch.alone && !score.is_active() && office.on.words) {\n                score.start();", """            } else if (office.quiet >= touch.alone && !began && office.on.words) {
                began = true;
                score.start();"""),
    ("        cloth.step, [&] {\n", "        cloth.step, [&, window] {\n"),
    ("void compose()\n{\n", """inline bool began {};

inline void film(const std::shared_ptr<Core::Window>& window, Board& on)
{
    static uint32_t frames {}, seen {}, heard {};
    static uint64_t zero {};
    if (!began) {
        return;
    }
    if (++frames == 2) {
        seen = get_io_manager()->capture_window(window, "call.mp4", 60.0);
        heard = get_io_manager()->capture_output("call.wav");
        zero = get_scheduler()->current_units();
    }
    if (on.done || frames > 75 * 60) {
        static bool over {};
        if (!std::exchange(over, true)) {
            get_io_manager()->stop_video_capture(seen);
            get_io_manager()->stop_audio_capture(heard);
            std::ofstream out("trace.txt");
            for (size_t i = 0; i < std::min(trace.count.load(), trace.places.size()); ++i) {
                const auto& place = trace.places[i];
                out << std::format("{:.3f} {} {} {} {}\\n", (1.0 * place.at - zero) / Config::get_sample_rate(), place.number, place.from, place.to, place.line);
            }
            out.close();
            frames = 80 * 60;
        } else if (frames > 81 * 60) {
            kill(getpid(), SIGINT);
        }
    }
}

void compose()
{
"""),
])
