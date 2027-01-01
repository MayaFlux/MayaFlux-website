"""The two recordings of lesson 3, each put together from eight that say what they are, so that a grain is known wherever it lands.

usage: journeys.py <folder with the sources>   writes media/audio/foundations/journey-one.wav and journey-two.wav
The sources are items of archive.org with the public domain mark or dedication, named here by the file in the folder.
"""
import pathlib, subprocess, sys, wave
import numpy as np

SITE = pathlib.Path(__file__).resolve().parents[4]
RATE, EACH = 48000, 3.75
# name, file, from which second, how loud in dB, who recorded it, where, and its item
JOURNEYS = {
    'journey-one': [
        ('cicadas', 'cicada.mp3', 38.75, -37, 'akile nazli kaya', 'Menteşe, Turkey', 'aporee_37508_42950'),
        ('a loom', 'loom.src', 34, -20, 'pit.sch', 'Kampala, Uganda', 'aporee_19525_22677'),
        ('bamboo flutes', 'flutes.mp3', 160.75, -27, 'thomasmartinnutt', 'Tagawa, Japan', 'aporee_55458_63394'),
        ('tree frogs', 'frogs.mp3', 77.5, -24, 'dick.valentine.music', 'Ubud, Bali', 'aporee_20698_24025'),
        ('hammer on a gong', 'forge.mp3', 40.5, -15, 'Xavier Vochelle', 'Solo, Java', 'aporee_53801_61505'),
        ('a man singing', 'suzhou.mp3', 22.5, -22, 'Carlos Santos', 'Suzhou, China', 'aporee_14877_17348'),
        ('a train', 'train.mp3', 124.25, -30, 'Wu Tsan-Cheng', 'Taoyuan, Taiwan', 'aporee_17020_19823'),
        ('mridangam', 'mridangam.mp3', 19.75, -13, 'V. Raghuraman', 'South India', 'Mridangam_sample'),
    ],
    'journey-two': [
        ('drips in a cave', 'drips.mp3', 57.5, -35, 'Mike Blow', 'Fujikawaguchiko, Japan', 'aporee_72102_84204'),
        ('children', 'children.mp3', 64.5, -25, 'thomasmartinnutt', 'Nokonoshima, Japan', 'aporee_67576_78227'),
        ('big drums', 'drums.src', 18.5, -15, 'Wu Tsan-Cheng', 'Taipei, Taiwan', 'aporee_18167_21100'),
        ('a santur', 'santur.mp3', 30.25, -24, 'matebehbudi', 'Tehran, Iran', 'aporee_53920_61641'),
        ('cows', 'cows.mp3', 212.75, -19, 'Felix Blume', 'St Joseph, Missouri', 'aporee_38610_44123'),
        ('a festival band', 'gion.mp3', 64.0, -17, 'thomasmartinnutt', 'Kitakyushu, Japan', 'aporee_52864_60397'),
        ('thunder', 'thunder.mp3', 136.5, -28, 'Felix Blume', 'Krabi, Thailand', 'aporee_41798_47650'),
        ('a singing bowl', 'bowl.mp3', 44.25, -30, 'Wenchang Wang', 'Beijing, China', 'aporee_40880_46658'),
    ],
}


def piece(path, begins, level):
    raw = subprocess.run(['ffmpeg', '-v', 'error', '-ss', str(begins), '-t', '3.6', '-i', path, '-af', 'highpass=f=70', '-ac', '1', '-ar', str(RATE),
                          '-f', 'f32le', '-'], capture_output=True, check=True).stdout
    sound = np.frombuffer(raw, '<f4').astype(float)
    sound = sound * 10 ** (level / 20) / np.sqrt((sound ** 2).mean())
    most = 10 ** (-1.5 / 20)
    knee = most * 0.7
    sound = np.where(abs(sound) > knee, np.sign(sound) * (knee + (most - knee) * np.tanh((abs(sound) - knee) / (most - knee))), sound)
    rise, fall = int(0.04 * RATE), int(0.25 * RATE)
    sound[:rise] *= np.linspace(0, 1, rise)
    sound[-fall:] *= np.linspace(1, 0, fall) ** 1.5
    whole = np.zeros(int(EACH * RATE))
    whole[:len(sound)] = sound[:len(whole)]
    return whole


if __name__ == '__main__':
    for name, parts in JOURNEYS.items():
        sound = np.concatenate([piece(pathlib.Path(sys.argv[1]) / file, begins, level) for _, file, begins, level, *_ in parts])
        with wave.open(str(SITE / f'media/audio/foundations/{name}.wav'), 'w') as to:
            to.setparams((1, 2, RATE, 0, 'NONE', ''))
            to.writeframes((np.clip(sound, -1, 1) * 32767).astype('<i2').tobytes())
