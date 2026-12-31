"""Put the three windows trio.sh filmed into one film, and what was logged into src/data. Usage: three.py <folder of the take> <site> <film> <data>, as max-three threePlaces, max-alike threeAlike, max-swapped threeSwapped or max-kept threeKept

Voiced is above on the left, the space above on the right, the board below on the left. The fourth corner is empty: the page writes there.
"""

import json
import subprocess
import sys
from pathlib import Path

import numpy as np

take, site, film, data = Path(sys.argv[1]), Path(sys.argv[2]), sys.argv[3], sys.argv[4]
RATE, FPS, WIDE, HIGH = 48000, 30, 1920, 1080
CROP = (120, 20)  # of the space's window, which is 1100 by 900

shown = np.loadtxt(take / "pictures.txt")
drawn = shown[:, 0] / RATE
seconds = int(drawn[-1] * FPS) / FPS
places = np.loadtxt(take / "places.txt")


def voiced(x, y):
    return [(x + 1) / 2 * 960, (1 - y) / 2 * 540]


def space(x, y):
    return [960 + (x + 1) / 2 * 1100 - CROP[0], (1 - y) / 2 * 900 - CROP[1]]


def board(x, y):
    return [x * 0.64, 540 + y * 0.64]


share = lambda at: [round(at[0] / WIDE, 4), round(at[1] / HIGH, 4)]
pieces = {}
taken, last = [], -1
for row, at, piece in zip(shown, drawn, shown[:, 1].astype(int)):
    # Where the boards differ, a piece is written down with its place on the board that is out
    place = [*share(board(row[2], row[3])), share(voiced(0, row[4]))[1]] if len(row) > 2 else []
    if (piece, place) != last and piece >= 0:
        taken.append([round(float(at), 3), int(piece), *place])
        last = (piece, place)
whole = {late: max((one[1] + one[2] for one in places if (one[0] >= 1000) == late), default=1) for late in (False, True)}
for number, begins, length, vx, vy, sx, sy, bx, by in places:
    if any(one[1] == number for one in taken):
        pieces[int(number)] = {"at": round(begins, 2), "wide": round(length / whole[number >= 1000] * 0.36, 4), "voiced": share(voiced(vx, vy)), "space": share(space(sx, sy)), "board": share(board(bx, by))}
speeds = [[float(one[0]), int(one[3]), float(one[4])] for one in (line.split() for line in open(take / "trio.txt"))]
hands = []
for sample, where, x, y, drag in np.loadtxt(take / "hands.txt"):
    at = [voiced, space, lambda x, y: board((x + 1) / 2 * 1500, (1 - y) / 2 * 900)][int(where)](x, y)
    hands.append([round(sample / RATE, 3), *share(at), int(drag)])
# With a question the lane of pieces grows by a strip, and the first strip moves up. The answers are what is numbered.
lanes, questions = [], []
if (take / "lanes.txt").exists():
    rows, asked = np.loadtxt(take / "lanes.txt"), [[int(one) for one in line.split()] for line in open(take / "questions.txt")]
    for sample, _, low, _, high, strips in rows:
        lanes.append([round(sample / RATE, 3), round(voiced(0, high - (high - low) / strips / 2)[1] / HIGH, 4)])
    starts = [row[0] / RATE for before, row in zip(rows, rows[1:]) if row[5] > before[5]]
    for start, alike in zip(starts, asked):
        spots = [next(one for one in places if int(one[0]) == piece) for piece in alike]
        questions.append({"at": round(start, 3), "alike": [[piece, *share(space(one[5], one[6])), *share(board(one[7], one[8]))] for piece, one in zip(alike, spots)]})
(site / f"src/data/{data}.json").write_text(json.dumps({"lanes": lanes, "questions": questions, "seconds": seconds, "taken": taken, "pieces": pieces, "speeds": [one for one in speeds if one[0] >= 0], "hands": hands}, separators=(",", ":")))

size = WIDE * HIGH * 3 // 2
raw, quiet = ["-f", "rawvideo", "-pix_fmt", "yuv420p"], ["ffmpeg", "-v", "error", "-y"]
# With a second recording there is a second space, seen while that recording is in
swaps = [int(line) for line in open(take / "swaps.txt")] if (take / "swaps.txt").exists() else []
other = ["-i", take / "w3.mp4"] if swaps else []
turns = [int(np.searchsorted(shown[:, 0], at)) for at in swaps] + [len(shown)]
seen = f"[3]crop=960:540:{CROP[0]}:{CROP[1]}[t];[s0][t]overlay=0:0:enable='between(n,{turns[0]},{turns[1] - 1})'[s];" if swaps else "[s0]null[s];"
mix = (f"[0]scale=960:540:flags=lanczos[v];[1]crop=960:540:{CROP[0]}:{CROP[1]}[s0];{seen}[2]crop=1500:844:0:0,scale=960:540:flags=lanczos[b];"
       f"color=0x0d0f12:s={WIDE}x{HIGH}:r=60[g];[g][v]overlay=0:0:shortest=1[a];[a][s]overlay=960:0[c];[c][b]overlay=0:540")
frames = subprocess.Popen([*quiet, "-i", take / "w0.mp4", "-i", take / "w1.mp4", "-i", take / "w2.mp4", *other, "-filter_complex", mix, *raw, "-"], stdout=subprocess.PIPE)
made = subprocess.Popen([*quiet, *raw, "-s", f"{WIDE}x{HIGH}", "-r", str(FPS), "-i", "-", "-i", take / "heard.wav", "-af", "volume=7dB", "-c:v", "libx264", "-preset", "medium", "-crf", "21",
    "-pix_fmt", "yuv420p", "-c:a", "aac", "-b:a", "160k", "-movflags", "+faststart", "-shortest", site / f"media/video/onboarding/{film}.mp4"], stdin=subprocess.PIPE)
tick, now = 0, frames.stdout.read(size)
for at in [*drawn[1:], seconds]:
    while tick / FPS < at and tick < round(seconds * FPS):
        made.stdin.write(now)
        tick += 1
    after = frames.stdout.read(size)
    now = after if len(after) == size else now
made.stdin.close()
frames.stdout.close()
print(len(taken), "pieces taken,", len(pieces), "different;", seconds, "s")
sys.exit(made.wait())
