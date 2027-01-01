"""Make the recordings and the drawings of lesson 2 of Foundations from the programs printed on its page.

usage: make.py write <project>   puts every take in the project's src/user_project.hpp
       make.py list              names every take and how many seconds it needs
       make.py draw <folder>     checks what the takes left in <folder> against where each playhead should be, and makes
                                 media/audio/foundations/read-*.m4a and src/data/foundationsReadings.json
"""
import json, pathlib, re, subprocess, sys, wave
import numpy as np

SITE = pathlib.Path(__file__).resolve().parents[4]
PAGE = SITE / 'src/content/tutorials/sculpting-data/foundations/02-sampling-and-taps.mdx'
RATE = 48000
SOURCES = {name: SITE / f'media/audio/foundations/reading-{name}.wav' for name in ('voice', 'duet')}
PARTS = {
    'voice': [('Where', 0.0), ('the mind', 0.24), ('is', 0.68), ('without', 0.92), ('fear', 1.28), ('and the', 1.7), ('head', 2.02), ('held', 2.33),
              ('high,', 2.75), ('where', 3.67), ('knowledge', 3.86), ('is', 4.24), ('free', 4.42)],
    'duet': [('sa', 0.0), ('ga', 0.33), ('pa', 0.66), ('ni', 1.0), ('sa', 1.25), ('pa', 1.75), ('sa', 2.0), ('pa', 2.5), ('ga', 2.75), ('ri', 3.0), ('sa', 3.5),
             ('pa', 4.0), ('sa', 4.25)],
}
WHOLE = 5.0


def exponential(a, b, d): return lambda t: a * (b / a) ** min(t / d, 1)
def linear(a, b, d): return lambda t: a + (b - a) * min(t / d, 1)


def triangle(lo, hi, v, s):
    def at(t):
        u = (s - lo + v * t) % (2 * (hi - lo))
        return lo + (u if u <= hi - lo else 2 * (hi - lo) - u)
    return at


def looped(a, b, speed=1.0, enters=0.0):
    return lambda t: None if t < enters else a + ((t - enters) * speed) % (b - a)


def bounced(a, b, speed, every, enters=0.0, backward=False):
    """A tap started over whenever its time is up; how long it has is read as it starts."""
    starts = [0.0]
    while starts[-1] < 60:
        starts.append(starts[-1] + every(starts[-1]))
    starts = np.array(starts)

    def at(t):
        if t < enters: return None
        since = t - enters - starts[np.searchsorted(starts, t - enters, 'right') - 1]
        return b - since * speed if backward else a + since * speed
    return at


def reading(at, ear, level=1.0): return {'at': at, 'ear': ear, 'level': level}


E, L = exponential, linear
def bounce(a=(0.5, 1.5), one=E(0.5, 0.03, 8), two=E(0.4, 0.05, 8), back=True):
    return [reading(bounced(*a, 1.0, one), 0), reading(bounced(*a, 0.5, two, 3.0, back), 1, 0.7)]
def swing(f=lambda t: np.sin(0.5 * t), g=lambda t: np.sin(0.75 * t), reach=1.5):
    return [reading(lambda t: 2 + reach * f(t), 0), reading(lambda t: 2 + reach * g(t), 1)]
def echoes(t_fork=8.0):
    return [reading(lambda t: t, 0), reading(lambda t: t - 0.4 if t > 0.4 else None, 0), reading(lambda t: t - L(0.3, 6, 40)(t) if t > 0.4 else None, 0, 0.6),
            reading(lambda t: t - triangle(1, 5, 0.2, 1)(t) if t > 1.1 else None, 0, 0.4), reading(lambda t: None if t < t_fork else t_fork - 3 + (t - t_fork) % 3, 0)]


# Each take: the heading its program stands under, what is changed in it, its seconds, and where its playheads should be.
TAKES = {
    'region': ('A Region of a Sound', None, 12, lambda: [reading(looped(0, 1), 0), reading(looped(1, 2.5), 0)]),
    'taps': ('Taps on a Sound', None, 15, lambda: [reading(looped(0, 5), 0), reading(looped(0, 5, 1.5, 2), 1, 0.8), reading(looped(0, 5, 2, 4), 2, 0.6)]),
    'taps_near': ('Taps on a Sound', ('.speed(1.5)', '.speed(1.001)'), 15, lambda: [reading(looped(0, 5), 0), reading(looped(0, 5, 1.001, 2), 1, 0.8), reading(looped(0, 5, 2, 4), 2, 0.6)]),
    'bounce': ('A Bouncing Ball', None, 13, bounce),
    'bounce_slow': ('A Bouncing Ball', ('exponential(0.5, 0.03, 8.0)', 'exponential(0.8, 0.01, 20.0)'), 24, lambda: bounce(one=E(0.8, 0.01, 20))),
    'bounce_moved': ('A Bouncing Ball', ('.region(rate / 2, rate * 3 / 2)', '.region(rate * 7 / 2, rate * 9 / 2)'), 13, lambda: bounce(a=(3.5, 4.5))),
    'bounce_linear': ('A Bouncing Ball', ('exponential(0.4, 0.05, 8.0)', 'linear(0.4, 0.05, 8.0)'), 13, lambda: bounce(two=L(0.4, 0.05, 8))),
    'bounce_forward': ('A Bouncing Ball', ('.backward()', ''), 13, lambda: bounce(back=False)),
    'equation': ('A Playhead That Obeys an Equation', None, 26, swing),
    'equation_shift': ('A Playhead That Obeys an Equation', ('t * 0.75', 't * 0.5003'), 26, lambda: swing(g=lambda t: np.sin(0.5003 * t))),
    'equation_wide': ('A Playhead That Obeys an Equation', ('rate * 1.5;', 'rate * 2.0;'), 26, lambda: swing(reach=2.0)),
    'equation_two': ('A Playhead That Obeys an Equation', ('std::sin(t * 0.50)', 'std::sin(t * 0.5) * std::sin(t * 0.13)'), 26, lambda: swing(f=lambda t: np.sin(0.5 * t) * np.sin(0.13 * t))),
    'drunk': ('A Drunken Playhead', None, 30, None),
    'fork': ('Forking the Past', None, 20, echoes),
}


def program(heading):
    found = re.search(r'^### ' + re.escape(heading) + r'$.*?^```cpp\n(.*?)^```$', PAGE.read_text(), re.M | re.S)
    assert found, heading
    return found[1]


def write(project):
    parts, calls = ['''#pragma once
#include "MayaFlux/MayaFlux.hpp"
#include "MayaFlux/Kinesis/Tendency/TimeMap.hpp"
#include <fstream>

void settings() { }

const std::string SOURCE = std::getenv("SOURCE"), TAKE = std::getenv("TAKE"), OUT = std::getenv("OUT");
'''], []
    for take, (heading, change, seconds, _) in TAKES.items():
        text = re.sub(r'#include .*\n', '', program(heading))
        if change:
            assert text.count(change[0]) == 1, (take, change)
            text = text.replace(*change)
        text = text.replace('create_sampler()', 'create_sampler(SOURCE)').replace('create_tap_set()', 'create_tap_set(SOURCE)').replace('create_tap_set(Config', 'create_tap_set(SOURCE, Config')
        more = ''
        if take == 'drunk':
            more = '    std::ofstream walked(OUT + ".path");\n    for (const auto at : path) walked << at << "\\n";\n'
        if take == 'fork':
            # What the microphone would hear is the recording, over and over, and C is pressed after eight seconds.
            text = text.replace('    auto recorder = ', '    auto heard = store(create_sampler(SOURCE));\n    heard->play_continuous(0, heard->slice_from_stream());\n    auto recorder = ')
            text = text.replace('Kriya::BufferOperation::capture_input_from(get_buffer_manager(), 0, 0)', 'Kriya::BufferOperation::capture_from(heard->get_buffer())')
            text, n = re.subn(r'    auto window = .*?window->show\(\);\n\n    on_key_pressed\(window, IO::Keys::C, (\[ring, forks\]\(\) \{.*?\n    \})\);', r'    const auto press = \1;', text, flags=re.S)
            assert n == 1
            more = '    schedule_sequence({ { 8.0, press } }, "pressed", Vruta::ProcessingToken::FRAME_ACCURATE);\n'
        end = text.rstrip().rindex('}')
        parts.append(f'namespace {take} {{\n{text[:end]}{more}\n    auto io = get_io_manager();\n    const auto capture = io->capture_output(OUT + ".wav");\n'
                     f'    schedule_sequence({{ {{ {seconds + 1}.0, [io, capture] {{ io->stop_audio_capture(capture); }} }} }}, "recording", Vruta::ProcessingToken::FRAME_ACCURATE);\n}}\n}}\n')
        calls.append(f'    if (TAKE == "{take}") {take}::compose();\n')
    parts.append('void compose()\n{\n' + ''.join(calls) + '}\n')
    (pathlib.Path(project) / 'src/user_project.hpp').write_text('\n'.join(parts))


def read(path):
    with wave.open(str(path)) as sound:
        return np.frombuffer(sound.readframes(sound.getnframes()), '<i2').reshape(-1, sound.getnchannels()).T / 32768


def peaks(x, per=50):
    step = RATE // per
    p = np.abs(x[:len(x) // step * step].reshape(-1, step)).max(1)
    return np.round(p / p.max() * 99).astype(int).tolist()


def walk(points, duration=120.0):
    points = np.array(points) / RATE
    return lambda t: float(np.interp(t, np.linspace(0, duration, len(points)), points))


def played(readings, source, seconds, live):
    """What the playheads would sound like, read from the recording at the places they should be."""
    out = np.zeros((2, int(seconds * RATE)))
    grid = np.arange(0, seconds, 1 / 2000)
    for r in readings:
        at = np.array([np.nan if (p := r['at'](t)) is None else p for t in grid])
        fine = np.arange(out.shape[1]) / RATE
        near = np.minimum((fine * 2000).astype(int), len(at) - 1)
        nxt = np.minimum(near + 1, len(at) - 1)
        jump = np.abs(at[nxt] - at[near]) > 0.02
        place = np.where(jump, at[near], at[near] + (at[nxt] - at[near]) * (fine * 2000 - near))
        silent = np.isnan(place)
        for ear in ((0, 1) if r['ear'] == 2 else (r['ear'],)):
            sound = source[ear % len(source)]
            where = np.nan_to_num(place) * RATE
            out[ear] += r['level'] * np.where(silent, 0, np.interp(where % len(sound) if live else where, np.arange(len(sound)), sound))
    return out


def draw(folder):
    folder, audio = pathlib.Path(folder), SITE / 'media/audio/foundations'
    sources = {name: read(path) for name, path in SOURCES.items()}
    data = {'sources': {name: {'src': f'/audio/foundations/reading-{name}.wav', 'seconds': WHOLE, 'peaks': peaks(np.abs(x).max(0)), 'parts': PARTS[name]} for name, x in sources.items()}, 'takes': {}}
    for take, (_, _, seconds, places) in TAKES.items():
        for name, source in sources.items():
            here = folder / f'{take}-{name}'
            subprocess.run(['ffmpeg', '-v', 'error', '-y', '-i', f'{here}.wav', '-ac', '2', '-c:a', 'pcm_s16le', f'{here}.flat.wav'], check=True)
            heard = read(f'{here}.flat.wav')
            readings = places() if places else [reading(walk([float(x) for x in pathlib.Path(f'{here}.path').read_text().split()]), 0)]
            should = played(readings, source, seconds, take == 'fork')
            assert np.abs(heard).max() > 0.01, f'{take} {name} is silent'
            # Line the two up by their first second and a half, then see how alike they stay.
            n = int(1.5 * RATE)
            a, b = np.fft.rfft(heard[0][:n * 2], 4 * n), np.fft.rfft(should[0][:n], 4 * n)
            c = np.fft.irfft(a * np.conj(b))[:n]
            late = int(np.argmax(c))
            alike = []
            for t in range(0, seconds - 1):
                for ear in (0, 1):
                    h, s = heard[ear][late + t * RATE:late + (t + 1) * RATE], should[ear][t * RATE:(t + 1) * RATE]
                    if len(h) == len(s) and np.abs(s).max() > 0.05 and np.abs(h).max() > 0.01:
                        A, B = np.abs(np.fft.rfft(h * np.hanning(len(h)))), np.abs(np.fft.rfft(s * np.hanning(len(s))))
                        alike.append((A * B).sum() / np.sqrt((A ** 2).sum() * (B ** 2).sum()))
            keep = min(seconds, heard.shape[1] / RATE - late / RATE)
            both = ['-af', 'pan=stereo|c0=c0|c1=c0'] if np.abs(heard[1]).max() < 0.001 else []
            key = f'{take}-{name}'.replace('_', '-')
            subprocess.run(['ffmpeg', '-v', 'error', '-y', '-ss', f'{late / RATE:.5f}', '-t', f'{keep:.3f}', '-i', f'{here}.flat.wav', *both, '-c:a', 'aac', '-b:a', '160k',
                            '-movflags', '+faststart', audio / f'read-{key}.m4a'], check=True)
            print(f'{key:24} begins {late / RATE:.3f}, {keep:5.2f} s, peak {np.abs(heard).max():.2f}, as it should be: middle {np.median(alike):.3f}, least {min(alike):.3f}')
            lines = []
            for r in readings:
                points, last = [], None
                for t in np.arange(0, keep, 1 / 100):
                    p = r['at'](float(t))
                    p = None if p is None else round(float(p), 3)
                    # Only where it turns: a straight stretch is its two ends, and a jump is a break.
                    if p is None: last = None; continue
                    if last is not None and abs(p - last) > 0.12: points.append(None)
                    points.append([round(float(t), 2), p]); last = p
                lines.append({'ear': r['ear'], 'level': r['level'], 'line': thin(points)})
            data['takes'][key] = {'src': f'/audio/foundations/read-{key}.m4a', 'source': name, 'seconds': round(keep, 2), 'reaches': round(keep, 2) if take == 'fork' else WHOLE, 'readings': lines}
    (SITE / 'src/data/foundationsReadings.json').write_text(json.dumps(data, separators=(',', ':')) + '\n')


def thin(points):
    out = []
    for p in points:
        if p and len(out) > 1 and out[-1] and out[-2] and abs(np.interp(out[-1][0], [out[-2][0], p[0]], [out[-2][1], p[1]]) - out[-1][1]) < 0.0008 and p[0] - out[-2][0] < 0.5:
            out[-1] = p
        else:
            out.append(p)
    return out


def show():
    for take, (_, _, seconds, _) in TAKES.items():
        for name in SOURCES:
            print(take, name, seconds + 9)


{'write': write, 'draw': draw, 'list': show}[sys.argv[1]](*sys.argv[2:])
