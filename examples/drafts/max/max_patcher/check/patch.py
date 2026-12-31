import sys
from pathlib import Path

p = Path(sys.argv[1])
t = p.read_text()
t = t.replace("/**\n * @brief A flow chart whose", '#include <csignal>\n#include <unistd.h>\n#include "drive.hpp"\n\n/**\n * @brief A flow chart whose', 1)
t = t.replace("names, surface]() mutable {\n", "names, surface, window, screen, drive = Drive {}]() mutable {\n        drive.step(*board, window, screen);\n", 1)
assert "drive.step" in t
p.write_text(t)
