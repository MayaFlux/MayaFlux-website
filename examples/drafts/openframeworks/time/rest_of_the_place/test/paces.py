"""Make src/data/paces.json from what the traced copy logged. Usage: paces.py <runs.txt> <steps.txt> <paces.json>

All in tenths of a millisecond of the film. A lane is a row of pairs: how long after the last run ended, and how long this one took. The string is a row of pairs too: how long until the next picture, and how many steps it took by then.
"""

import json
import sys

KINDS = {1: "ahead", 2: "picture", 3: "left", 4: "right", 5: "cells", 6: "broken"}
pictures = [(round(float(a) * 1e4), int(b)) for a, b in (line.split() for line in open(sys.argv[2]))]
end = pictures[-1][0]
lanes = {name: [] for name in KINDS.values()}
last = dict.fromkeys(lanes, 0)
for line in sorted(open(sys.argv[1]), key=lambda one: float(one.split()[1])):
    kind, a, b = line.split()
    a, b, name = round(float(a) * 1e4), round(float(b) * 1e4), KINDS[int(kind)]
    if 0 <= a < end:
        lanes[name] += [a - last[name], max(b - a, 1)]
        last[name] = max(b, a + 1)
string = [n for (a, x), (b, y) in zip(pictures, pictures[1:]) for n in (b - a, y - x)]
json.dump({"end": end, "string": string, **lanes}, open(sys.argv[3], "w"), separators=(",", ":"))
