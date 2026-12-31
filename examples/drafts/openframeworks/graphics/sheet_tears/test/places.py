"""Make what the page shows and plays from what the traced copy wrote. Usage: places.py <folder of the take> <site>

media/video/onboarding/relations-sheet.mp4  the film, each picture at the moment of the sound it belongs to
media/audio/onboarding/relations-sheet-places.m4a  each of the 14 places by itself, one after another, EVERY seconds apart
src/data/sheetPlaces.json  where the places are in the picture, and when threads let go
src/data/sheetWaves.bin  a fiftieth of a second of every place and both ears, twelve times a second, as signed bytes
"""

import json
import subprocess
import sys
from pathlib import Path

import numpy as np
from scipy.io import wavfile
from scipy.signal import lfilter

take, site = Path(sys.argv[1]), Path(sys.argv[2])
RATE, EVERY = 48000, 22
drawn = np.loadtxt(take / "pictures.txt", dtype=int)
count = int(np.ceil(drawn[-1] / RATE * 60)) * RATE // 60
seconds = count / RATE

# The sound as Sheet::listen makes it: seven places added for each ear, less what stands still.
speed = np.fromfile(take / "speeds.f32", np.float32).reshape(-1, 14).astype(float)
signed = speed * ([900.0 if p % 2 == 0 else -900.0 for p in range(7)] * 2)
place = (signed - lfilter([0.007], [1, -0.993], signed, axis=0))[2 * RATE:][:count]
place = np.vstack([place, np.zeros((count - len(place), 14))])
ears = np.stack([place[:, :7].sum(1), place[:, 7:].sum(1)], 1)
wavfile.write(take / "sheet.wav", RATE, (0.6 * np.tanh(ears) * 32767).astype(np.int16))
alone = np.zeros(14 * EVERY * RATE)
fade = np.minimum(1, np.minimum(np.arange(count), np.arange(count)[::-1]) / 480)
for k in range(14):
    alone[k * EVERY * RATE:][:count] = 0.6 * np.tanh(place[:, k]) * fade
wavfile.write(take / "alone.wav", RATE, (alone * 32767).astype(np.int16))

# Where the places are in the picture: as the shader lays the cloth, seen as compose() looks at it.
def look(eye):
    ahead = -eye / np.linalg.norm(eye)
    right = np.cross(ahead, [0, 1, 0])
    right /= np.linalg.norm(right)
    return np.stack([right, np.cross(right, ahead), ahead])

eye = np.array([0.2, -0.3, 2.3])
turn, tan = look(eye), np.tan(np.radians(22.5))
high = np.loadtxt(take / "heights.txt")
at = np.arange(0, seconds + 0.05, 0.05)
where = np.zeros((len(at), 14, 2))
for k in range(14):
    ear, p = divmod(k, 7)
    column = int(72 * (0.12 + 0.76 * ((0.618 * (p + 1) + 0.37 * ear) % 1)))
    row = int(40 * (p + 0.3 + 0.4 * ear) / 7)
    h = np.interp(at * RATE, high[:, 0], high[:, 1 + k])
    spot = np.stack([np.full_like(h, 3.5 * ((column + 1) / 73 - 0.5)), np.full_like(h, 1.96 * (0.5 - (row + 1) / 41)), 0.6 * h], 1)
    x, y, z = ((spot - eye) @ turn.T).T
    where[:, k] = np.stack([0.5 + 0.5 * x / z / tan * 9 / 16, 0.5 - 0.5 * y / z / tan], 1)
torn = np.loadtxt(take / "tears.txt", dtype=int)
torn = torn[torn[:, 0] >= 0]
(site / "src/data/sheetPlaces.json").write_text(json.dumps({
    "seconds": round(seconds, 4), "every": EVERY,
    "where": (where * 1000).round().astype(int).reshape(len(at), 28).tolist(),
    "torn": (torn[:, 0] / RATE * 1000).round().astype(int).tolist(),
}, separators=(",", ":")))

# What is drawn of the sound begins where the ear's wave rises through nothing, so that it stands still.
LONG, POINTS = RATE // 50, 80
waves = []
for t in np.arange(0, seconds - 0.06, 1 / 12):
    for ear in (0, 1):
        from_ = int(t * RATE)
        look_at = ears[from_:from_ + 1500, ear]
        rises = np.flatnonzero((look_at[:-1] <= 0) & (look_at[1:] > 0))
        from_ += int(rises[0]) if len(rises) else 0
        both = np.column_stack([place[:, ear * 7:ear * 7 + 7][from_:from_ + LONG], ears[from_:from_ + LONG, ear]])
        both = np.vstack([both, np.zeros((LONG - len(both), 8))])
        waves.append(both.reshape(POINTS, -1, 8).mean(1).T)
waves = np.array(waves)
(site / "src/data/sheetWaves.bin").write_bytes((np.clip(waves / 2, -1, 1) * 127).astype(np.int8).tobytes())
print("seconds", seconds, "windows", len(waves) // 2, "over the edge", float((abs(waves) > 2).mean()), "torn", len(torn))
print("first positions", where[0].round(2).tolist(), "outside", int(((where < 0) | (where > 1)).any(2).sum()))

# The film, and the places alone
video, audio = site / "media/video/onboarding", site / "media/audio/onboarding"
audio.mkdir(parents=True, exist_ok=True)
WIDE, HIGH = 1280, 720
size = WIDE * HIGH * 3 // 2
raw = ["-f", "rawvideo", "-pix_fmt", "yuv420p"]
quiet = ["ffmpeg", "-v", "error", "-y"]
sound = subprocess.Popen([*quiet, "-i", take / "alone.wav", "-c:a", "aac", "-b:a", "96k", "-movflags", "+faststart", audio / "relations-sheet-places.m4a"])
frames = subprocess.Popen([*quiet, "-i", take / "sheet.mp4", "-vf", f"scale={WIDE}:{HIGH}:flags=lanczos", *raw, "-"], stdout=subprocess.PIPE)
made = subprocess.Popen([*quiet, *raw, "-s", f"{WIDE}x{HIGH}", "-r", "60", "-i", "-", "-i", take / "sheet.wav", "-c:v", "libx264", "-preset", "medium", "-crf", "25",
    "-pix_fmt", "yuv420p", "-c:a", "aac", "-b:a", "192k", "-movflags", "+faststart", video / "relations-sheet.mp4"], stdin=subprocess.PIPE)
tick, now = 0, frames.stdout.read(size)
for sample in [*drawn[1:], count]:
    while tick / 60 < sample / RATE and tick < round(seconds * 60):
        made.stdin.write(now)
        tick += 1
    after = frames.stdout.read(size)
    now = after if len(after) == size else now
made.stdin.close()
sys.exit(made.wait() or sound.wait())
