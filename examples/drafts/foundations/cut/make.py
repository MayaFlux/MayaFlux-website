"""Make the recordings and the drawings of lesson 3 of Foundations from the programs printed on its page.

usage: make.py write <project>   puts every take in the project's src/user_project.hpp
       make.py list              names every take and how many seconds it needs
       make.py draw <folder>     turns what the takes left in <folder> into media/audio/foundations/ and src/data/foundationsCut.json
"""
import json, pathlib, re, subprocess, sys, wave
import numpy as np

SITE = pathlib.Path(__file__).resolve().parents[4]
PAGE = SITE / 'src/content/tutorials/sculpting-data/foundations/03-cut-measure-recompose.mdx'
# Thirty seconds each, in mono, from radio aporee, with the public domain mark:
# loom, "Bukoto, Kampala, Uganda - loom" by pit.sch, archive.org/details/aporee_19525_22677, from 0:13.
# drums, "Freedom Square, Taiwan - drums" by Wu Tsan-Cheng, archive.org/details/aporee_18167_21100, from 0:00.
SOURCES = {name: SITE / f'media/audio/foundations/{name}.wav' for name in ('loom', 'drums')}
TRIES = ('contrary', 'scales', 'retold')
RATE = 48000

# Each take: the heading its program stands under, what is changed in it, how long it is recorded, and what reads the result.
VARIANCE = '.select_by({ { .by = MeasuredBy::STATISTICS, .statistics = StatisticalMethod::VARIANCE } })'
ONCE, CROSSING = [[0, 1, 0]], [[0, 1, -1], [0, -1, 1]]  # lane, speed, side
TAKES = {
    'quiet': ('Quiet to Loud', None, 30, ONCE),
    'likeness': ('A Path of Likeness', None, 31, ONCE),
    'cloud': ('A Cloud Across the Room', None, 20, ONCE),
    'place': ('The Recording Keeps Its Place', None, 30, ONCE),
    'contrary': ('Contrary Motion', None, 32, CROSSING),
    'contrary_half': ('Contrary Motion', ('.speed(-1.0)', '.speed(-0.5)'), 45, [[0, 1, -1], [0, -0.5, 1]]),
    'contrary_fine': ('Contrary Motion', ('get_sample_rate() / 10', 'get_sample_rate() / 40'), 32, CROSSING),
    'contrary_variance': ('Contrary Motion', ('.select()', VARIANCE), 32, CROSSING),
    'scales': ('The Same Gesture at Three Scales', None, 31, [[0, 1, 0], [1, 1, 0], [2, 1, 0]]),
    'retold': ('Retold by Its Own Pieces', None, 33, ONCE),
    'retold_likeness': ('Retold by Its Own Pieces', ('GrainOrder::FOLLOW', 'GrainOrder::LIKENESS'), 33, ONCE),
    'retold_contour': ('Retold by Its Own Pieces', ('.scatter(told)', '.contour({})'), 30, ONCE),
    'retold_place': ('Retold by Its Own Pieces', ('ScatterField::NOVELTY', 'ScatterField::PLACE'), 33, ONCE),
}


def source(take):
    return 'drums' if take.startswith(TRIES) else 'loom'


def program(heading):
    page = PAGE.read_text()
    found = re.search(r'^### ' + re.escape(heading) + r'$.*?^```cpp\n(.*?)^```$', page, re.M | re.S)
    assert found, heading
    return found[1]


def write(project):
    out = pathlib.Path(project) / 'src/user_project.hpp'
    parts = ['''#pragma once
#include "MayaFlux/MayaFlux.hpp"
#include "MayaFlux/WorkflowIncludes.hpp"
#include <fstream>

void settings() { }

/** Where each grain came from and where it went, a line each: lane, first frame, length, first frame in the result, weight, left, right. */
void note(const std::string& take, const auto& grains, const auto& sound, const Granular::ScatterTransformerConfig* config)
{
    static int lane = 0;
    std::ofstream to(take + ".rows", lane ? std::ios::app : std::ios::trunc);
    const auto& regions = grains.data.regions;
    const auto frames = [&](size_t i) { return regions[i].end_coordinates[0] - regions[i].start_coordinates[0] + 1; };
    if (config) {
        const auto table = Granular::scatter_table(regions, sound, *config);
        for (size_t row = 0; row < table.grain.size(); ++row) {
            const auto& level = table.levels[row];
            to << lane << ' ' << regions[table.grain[row]].start_coordinates[0] << ' ' << frames(table.grain[row]) << ' ' << table.start[row]
               << ' ' << table.weight[row] << ' ' << level.front() << ' ' << level.back()
               << ' ' << double(std::ranges::max_element(table.shape[row]) - table.shape[row].begin()) / double(std::max<size_t>(table.shape[row].size() - 1, 1)) << '\\n';
        }
    } else {
        uint64_t at = 0;
        for (size_t i = 0; i < regions.size(); ++i) {
            to << lane << ' ' << regions[i].start_coordinates[0] << ' ' << frames(i) << ' ' << at << " 1 1 1 0.5\\n";
            at += frames(i);
        }
    }
    ++lane;
}
''']
    calls = []
    for take, (heading, change, seconds, _) in TAKES.items():
        text = program(heading).replace('#include "MayaFlux/WorkflowIncludes.hpp"\n', '')
        if change:
            assert text.count(change[0]) == 1, (take, change)
            text = text.replace(*change)
        assert text.count('vega.read_audio()') == 1
        text = text.replace('vega.read_audio()', f'vega.read_audio("{SOURCES[source(take)]}")')
        chain = re.search(r'(Granular::Grains\(sound\).*)\.(?:(joined)\(\)|scatter\((\w+)\)|(contour)\(\{\}\))\.to_\w+\(\);\n', text)
        assert chain, take
        told = f'&{chain[3]}' if chain[3] else 'nullptr'
        text = text[:chain.end()] + f'    note("{take}", {chain[1]}.found(), sound, {told});\n' + text[chain.end():]
        end = text.rstrip().rindex('}')
        # A recording the program made is written as it is. Played with | Audio, 0.6.1 reads what to_container() gives two blocks at a time.
        made = re.search(r'(\w+) \| Audio;', text)
        text = text[:end] + (f'    get_io_manager()->write({made[1]}, "{take}.wav");\n}}\n' if made else f'''
    auto io = get_io_manager();
    const auto capture = io->capture_output("{take}.wav");
    schedule_sequence({{ {{ {seconds + 1}.0, [io, capture] {{ io->stop_audio_capture(capture); }} }} }}, "recording", Vruta::ProcessingToken::FRAME_ACCURATE);
}}
''')
        parts.append(f'namespace {take} {{\n{text}}}\n')
        calls.append(f'    if (take == "{take}") {take}::compose();\n')
    parts.append(f'const std::string SOURCE = "{SOURCES["loom"]}";\n' + (pathlib.Path(__file__).parent / 'figures.hpp').read_text())
    calls.append('    if (take == "figures") figures::compose();\n')
    parts.append('void compose()\n{\n    const std::string take = std::getenv("TAKE");\n' + ''.join(calls) + '}\n')
    out.write_text('\n'.join(parts))


def read(path):
    with wave.open(str(path)) as sound:
        assert sound.getsampwidth() == 2, path
        return np.frombuffer(sound.readframes(sound.getnframes()), '<i2').reshape(-1, sound.getnchannels()).T / 32768


def peaks(channel, seconds, per=40):
    """The loudest sample of every fortieth of a second, 0 to 99."""
    step = RATE // per
    whole = np.zeros(int(round(seconds * per)) * step)
    whole[:min(len(channel), len(whole))] = channel[:len(whole)]
    return np.round(np.abs(whole.reshape(-1, step)).max(1) * 99).astype(int).tolist()


def explain(folder):
    """What the explanations draw, in hundredths of a second."""
    figures = {}
    for line in (folder / 'figures.rows').read_text().splitlines():
        name, *numbers = line.split()
        a, n, o, more = map(float, numbers)
        figures.setdefault(name, []).append([round(a / RATE * 100), round(n / RATE * 100), round(o / RATE * 100), round(more, 3)])
    figures['limits'] = [float(x) for x in (folder / 'figures.limits').read_text().split()]
    # How loud each tenth of a second is, for every amount of a contour.
    for amount in ('-0.5', '+0.0', '+0.5', '+1.0', '+1.5'):
        sound = folder / f'contour{amount}.flat.wav'
        subprocess.run(['ffmpeg', '-v', 'error', '-y', '-i', folder / f'contour{amount}.wav', '-c:a', 'pcm_s16le', sound], check=True)
        tenths = read(sound)[0][:30 * RATE].reshape(-1, RATE // 10 * 5)
        figures[f'contour{amount}'] = [round(float(x), 4) for x in np.sqrt((tenths ** 2).mean(1))]
    # The cloud: when each grain starts, how far to the right it is, where in it the top of its envelope is, and where it came from.
    figures['cloud'] = []
    for line in (folder / 'cloud.rows').read_text().splitlines():
        _, a, n, o, weight, left, right, top = map(float, line.split())
        figures['cloud'].append([round(a / RATE * 100), round(n / RATE * 1000), round(o / RATE * 1000), round(right / (left + right + 1e-9), 2), round(top, 2)])
    original = read(SOURCES['loom'])[0]
    figures['recording'] = peaks(original, len(original) / RATE, 10)
    (SITE / 'src/data/foundationsCutFigures.json').write_text(json.dumps(figures, separators=(',', ':')) + '\n')
    print('figures', {name: len(rows) for name, rows in figures.items()})


def draw(folder):
    folder = pathlib.Path(folder)
    explain(folder)
    audio = SITE / 'media/audio/foundations'
    audio.mkdir(parents=True, exist_ok=True)
    originals = {name: read(path)[0] for name, path in SOURCES.items()}
    data = {'sources': {name: {'src': f'/audio/foundations/{name}.wav', 'seconds': len(sound) / RATE, 'peaks': peaks(sound, len(sound) / RATE)}
                        for name, sound in originals.items()}, 'takes': {}}
    for take, (_, _, seconds, heads) in TAKES.items():
        original = originals[source(take)]
        length = len(original) / RATE
        sound = folder / f'{take}.flat.wav'
        subprocess.run(['ffmpeg', '-v', 'error', '-y', '-i', folder / f'{take}.wav', '-c:a', 'pcm_s16le', sound], check=True)
        heard = read(sound)
        rows = [line.split() for line in (folder / f'{take}.rows').read_text().splitlines()]
        # A contour leaves every grain where it was.
        in_place = take == 'place' or bool(TAKES[take][1] and 'contour' in TAKES[take][1][1])
        lanes = []
        for lane in range(max(int(row[0]) for row in rows) + 1):
            grains = [[int(r[1]), int(r[2]), int(r[3]), *(round(float(x), 2) for x in r[4:7])] for r in rows if int(r[0]) == lane]
            if in_place:
                grains = [[a, n, a, *rest] for a, n, _, *rest in grains]
            lanes.append(grains)
        last = max(g[2] + g[1] for lane in lanes for g in lane) / RATE
        loops = len(heads) > 1
        assert heard.shape[1] / RATE > (seconds if loops else last) - 0.01, f'{take} is cut short: {heard.shape[1] / RATE}'
        # The result starts where the first sound of the take does, as near as a block.
        begins = int(np.argmax(np.abs(heard).max(0) > 0)) / RATE if loops else 0
        keep = seconds if loops else (length if in_place else last)
        drawn = []
        for grains in lanes:
            if loops:
                laid = np.concatenate([original[a:a + n] for a, n, *_ in grains])
                left = right = peaks(laid, last)
            else:
                left, right = (peaks(heard[c][int(begins * RATE):], keep) for c in (0, -1))
            drawn.append({'grains': [[round(a / RATE, 3), round(n / RATE, 3), round(o / RATE, 3), *rest] for a, n, o, *rest in grains],
                          'left': left, **({} if left == right else {'right': right})})
        name = take.replace('_', '-')
        subprocess.run(['ffmpeg', '-v', 'error', '-y', '-ss', f'{begins:.4f}', '-t', f'{keep:.3f}', '-i', sound,
                        '-c:a', 'aac', '-b:a', '160k', '-movflags', '+faststart', audio / f'cut-{name}.m4a'], check=True)
        level = 20 * np.log10(np.sqrt((heard ** 2).mean(1)) + 1e-9)
        print(f'{take:18} rows {[len(l) for l in lanes]} begins {begins:.3f} keeps {keep:.2f} of {heard.shape[1] / RATE:.2f} s, peak {np.abs(heard).max():.2f}, dB {level.round(1)}')
        data['takes'][name] = {'src': f'/audio/foundations/cut-{name}.m4a', 'source': source(take), 'seconds': round(keep, 3), 'laid': round(keep if not loops else last, 3),
                               'heads': heads, 'lanes': drawn}
    (SITE / 'src/data/foundationsCut.json').write_text(json.dumps(data, separators=(',', ':')) + '\n')


def show():
    print('figures', 25)
    for take, (_, _, seconds, _) in TAKES.items():
        print(take, seconds + 14 if 'sampler' in program(TAKES[take][0]) or 'tap_set' in program(TAKES[take][0]) else 14)


{'write': write, 'draw': draw, 'list': show}[sys.argv[1]](*sys.argv[2:])
