"""Make what the page shows from what the traced copy wrote. Usage: body.py <folder of the take> <site>

media/video/onboarding/relations-body.mp4  the film, each picture at the moment it was drawn, and closer to the body
src/data/bodyBreath.json  when each breath begins, and twelve times a second how loud each tone is and how hard the air swings along the pipe
"""

import json
import subprocess
import sys
from pathlib import Path

import numpy as np
from scipy.io import wavfile

take, site = Path(sys.argv[1]), Path(sys.argv[2])
rows = np.loadtxt(take / "air.txt")
seconds = int(rows[-1, 0] * 60) / 60
rate, sound = wavfile.read(take / "body.wav")
sound = sound.astype(float).mean(1)
sound /= abs(sound).max()

# How loud every tone is, from 40 to 1100 Hz, looked at for a quarter of a second at a time
FROM, TO, BINS, EVERY = 40, 1100, 212, 12
hold = rate // 4
at = np.arange(0, seconds, 1 / EVERY)
tones = []
for t in at:
    middle = int(t * rate)
    part = np.zeros(hold)
    begin, end = max(0, middle - hold // 2), min(len(sound), middle + hold // 2)
    part[:end - begin] = sound[begin:end]
    heard = abs(np.fft.rfft(part * np.hanning(hold), 4 * rate // 4 * 4)) / hold * 4
    each = np.linspace(FROM, TO, BINS + 1)
    tones.append([heard[int(a * 4):int(b * 4) + 1].max() for a, b in zip(each, each[1:])])
tones = np.array(tones)
tones = np.clip(1 + 20 * np.log10(np.maximum(tones / tones.max(), 1e-6)) / 36, 0, 1)
air = np.array([np.interp(at, rows[:, 0], rows[:, 3 + k]) for k in range(12)]).T
air /= np.quantile(air, 0.995)
takes = [round(float(rows[rows[:, 1] == v][0, 0]), 3) for v in range(3)]
(site / "src/data/bodyBreath.json").write_text(json.dumps({"seconds": seconds, "takes": takes, "every": EVERY, "from": FROM, "to": TO,
    "tones": (tones * 99).round().astype(int).tolist(), "air": (np.clip(air, 0, 1) * 99).round().astype(int).tolist()}, separators=(",", ":")))

WIDE, HIGH = 1280, 720
size = WIDE * HIGH * 3 // 2
raw, quiet = ["-f", "rawvideo", "-pix_fmt", "yuv420p"], ["ffmpeg", "-v", "error", "-y"]
frames = subprocess.Popen([*quiet, "-i", take / "body.mp4", "-vf", f"crop=1760:990:420:405,scale={WIDE}:{HIGH}:flags=lanczos", *raw, "-"], stdout=subprocess.PIPE)
made = subprocess.Popen([*quiet, *raw, "-s", f"{WIDE}x{HIGH}", "-r", "60", "-i", "-", "-i", take / "body.wav", "-c:v", "libx264", "-preset", "medium", "-crf", "21",
    "-pix_fmt", "yuv420p", "-c:a", "aac", "-b:a", "192k", "-movflags", "+faststart", "-shortest", site / "media/video/onboarding/relations-body.mp4"], stdin=subprocess.PIPE)
tick, now = 0, frames.stdout.read(size)
for drawn in [*rows[1:, 0], seconds]:
    while tick / 60 < drawn and tick < round(seconds * 60):
        made.stdin.write(now)
        tick += 1
    after = frames.stdout.read(size)
    now = after if len(after) == size else now
made.stdin.close()
sys.exit(made.wait())
