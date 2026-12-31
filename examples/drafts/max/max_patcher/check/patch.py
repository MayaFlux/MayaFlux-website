import sys
from pathlib import Path

p = Path(sys.argv[1])
t = p.read_text()
t = t.replace("/**\n * @brief A flow chart whose", '#include <csignal>\n#include <unistd.h>\n#include "drive.hpp"\n\n/**\n * @brief A flow chart whose', 1)
t = t.replace("surface]() mutable {\n        bring_in(*board);", "surface, window, drive = Drive {}]() mutable {\n        drive.step(*board, window);\n        bring_in(*board);", 1)
assert "drive.step" in t
p.write_text(t)
