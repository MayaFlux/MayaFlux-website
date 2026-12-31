"""Lay a recorded film out at the moments its pictures were drawn. The recorder keeps one frame for each picture, and a program that draws 58 a second comes out short.

Usage: retime.py <film.mp4> <sound.wav> <steps.txt> <out.mp4>. The first number on each line of steps.txt is when that picture was drawn.
"""

import subprocess
import sys

film, sound, log, out = sys.argv[1:]
WIDE, HIGH, RATE = 1400, 630, 60
drawn = [float(line.split()[0]) for line in open(log)]
size = WIDE * HIGH * 3 // 2
quiet = ["ffmpeg", "-v", "error", "-y"]
frames = subprocess.Popen([*quiet, "-i", film, "-f", "rawvideo", "-pix_fmt", "yuv420p", "-"], stdout=subprocess.PIPE)
made = subprocess.Popen([*quiet, "-f", "rawvideo", "-pix_fmt", "yuv420p", "-s", f"{WIDE}x{HIGH}", "-r", str(RATE), "-i", "-", "-i", sound,
    "-c:v", "libx264", "-preset", "medium", "-crf", "21", "-pix_fmt", "yuv420p", "-c:a", "aac", "-b:a", "192k", "-movflags", "+faststart", "-shortest", out], stdin=subprocess.PIPE)
tick, now = 0, frames.stdout.read(size)
for at in drawn[1:]:
    after = frames.stdout.read(size)
    while tick / RATE < at:
        made.stdin.write(now)
        tick += 1
    if len(after) < size:
        break
    now = after
made.stdin.close()
frames.stdout.close()
sys.exit(made.wait())
