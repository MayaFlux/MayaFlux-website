"""Make the films and strips of lesson 5 of Foundations from the programs and shaders printed on its page.

usage: make.py write <project>            puts every program in the project, each with a log of the numbers it gives its pictures
       make.py list                       names every film
       make.py figures <material>         draws what the explanations say from the same pictures
       make.py draw <folder> <material>   makes media/video/foundations/ and adds to src/data/foundationsFilms.json
"""
import json, pathlib, re, subprocess, sys
from concurrent.futures import ThreadPoolExecutor
import numpy as np

SITE = pathlib.Path(__file__).resolve().parents[4]
PAGE = SITE / 'src/content/tutorials/sculpting-data/foundations/05-a-picture-made-of-many.mdx'
IMAGES, FILMS = SITE / 'public/images/foundations', SITE / 'media/video/foundations'
SECONDS = 20
# Each program: what it reads, and the line of it after which its numbers are written down.
PROGRAMS = {
    'pile': ('faces', 'set.level(i, 0.02 + std::pow(wave, 6.0));', 'note("level", i, std::pow(wave, 6.0));'),
    'stones': ('actors', 'set.level(i, value);', 'note("level", i, value);'),
    'emerge': ('faces', '* std::sin(t * 0.9 + 2.0);', 'note("dial", 0, dial); note("spread", 0, spread);'),
    'moments': ('film', 'set.cut(static_cast<size_t>(next->first), next->second);', 'note("cut", next->first, next->second);'),
    'paint': ('film', '*depth += ', 'note("depth", 0, *depth);'),
}


def films():
    """Every program of the page as printed, and with each of its changes, as the page lists them."""
    page = PAGE.read_text()
    found = {}
    for block in re.findall(r"^  \{ id: '[^\n]*?take: '\w+'.*?\},$(?=\n  \{ id|\n\];)", page, re.S | re.M):
        name, take = re.match(r"  \{ id: '([^']+)'.*?take: '(\w+)'", block, re.S).groups()
        found[take] = (name, take, None)
        for key, old, new in re.findall(r"\{ take: '([^']+)', from: '(.*?)', to: '(.*?)' \}", block):
            found[key.replace('-', '_')] = (name, take, (old, new))
    return found


def write(project):
    project, page = pathlib.Path(project), PAGE.read_text()
    (project / 'data/shaders').mkdir(parents=True, exist_ok=True)
    helper = re.search(r'^inline std::vector<std::string> pictures.*?^\}$', page, re.S | re.M)[0]
    parts, calls = ['''#pragma once
#include "MayaFlux/MayaFlux.hpp"
#include "MayaFlux/Kakshya/Source/DynamicVideoStream.hpp"
#include "MayaFlux/Kinesis/Tendency/TimeMap.hpp"
#include <fstream>

const std::string TAKE = std::getenv("TAKE"), OUT = std::getenv("OUT"), MATERIAL = std::getenv("MATERIAL");
uint32_t film = 0, heard = 0;
std::chrono::steady_clock::time_point begun;
std::ofstream numbers;

void note(const char* what, size_t which, double value)
{
    if (film)
        numbers << what << ' ' << std::chrono::duration<double>(std::chrono::steady_clock::now() - begun).count() << ' ' << which << ' ' << value << '\\n';
}

void record(const std::shared_ptr<Core::Window>& window)
{
    auto io = get_io_manager();
    numbers.open(OUT + ".log.txt");
    schedule_sequence({ { 1.5, [io, window] { begun = std::chrono::steady_clock::now(); film = io->capture_window(window, OUT + ".mp4", 60.0); heard = io->capture_output(OUT + ".wav"); } } }, "film", Vruta::ProcessingToken::FRAME_ACCURATE);
    schedule_sequence({ { 1.5 + %d + 0.3, [io] { io->stop_video_capture(film); io->stop_audio_capture(heard); film = 0; numbers.close(); } } }, "stop", Vruta::ProcessingToken::FRAME_ACCURATE);
}

''' % SECONDS + helper], []
    settings = None
    for key, (name, take, change) in films().items():
        part = re.search(r'<LessonProgram id="' + name + r'">\n(.*?)<Fragment slot="says">', page, re.S)[1]
        code = [c for c in re.findall(r'^```cpp\n(.*?)^```$', part, re.S | re.M) if 'void compose()' in c][0]
        glsl = re.search(r'^```glsl\n(.*?)^```$', part, re.S | re.M)
        glsl = glsl[1] if glsl else ''
        if change:
            assert (code + glsl).count(change[0]) == 1, (key, change, (code + glsl).count(change[0]))
            code, glsl = code.replace(*change), glsl.replace(*change)
        code = re.sub(r'#include .*\n\n?', '', code)
        own = re.search(r'^void settings\(\) \{.*?^\}\n\n', code, re.S | re.M)[0]
        assert settings in (None, own)
        settings, code = own, code.replace(own, '')
        if glsl:
            (project / f'data/shaders/{key}.frag').write_text(glsl)
            code = re.sub(r'"\w+\.frag"', f'"{key}.frag"', code)
        reads, after, log = PROGRAMS[take]
        if change and take == 'emerge' and 'spread = 0.0' in code:
            after = 'spread = 0.0;'
        at = code.index('\n', code.index(after))
        code = code[:at + 1] + '        ' + log + '\n' + code[at + 1:]
        code = code.replace('"path/to/stills"', f'MATERIAL + "/{reads}"').replace('"path/to/film.mkv"', 'MATERIAL + "/staffs.mp4"').replace('"path/to/painted.png"', 'MATERIAL + "/painted.png"')
        code = code.replace('create_sampler()', 'create_sampler(MATERIAL + "/lesson4_drums.wav")')
        assert 'path/to' not in code, key
        end = code.rstrip().rindex('}')
        parts.append(f'namespace {key} {{\n{code[:end]}    record(window);\n}}\n}}\n')
        calls.append(f'    if (TAKE == "{key}") {key}::compose();\n')
    (project / 'src/user_project.hpp').write_text('\n'.join(parts[:1] + [settings] + parts[1:] + ['void compose()\n{\n' + ''.join(calls) + '}\n']))


def draw(folder, material):
    folder = pathlib.Path(folder)
    FILMS.mkdir(parents=True, exist_ok=True)
    place = SITE / 'src/data/foundationsFilms.json'
    data = json.loads(place.read_text())
    hard = {'emerge': '31', 'emerge_dust': '36'}

    def one(key):
        _, take, _ = films()[key]
        here, name = folder / key, key.replace('_', '-')
        sound = ['-i', f'{here}.wav', '-af', 'pan=stereo|c0=c0|c1=c0', '-c:a', 'aac', '-b:a', '160k'] if take == 'paint' else ['-an']
        if take == 'paint':
            command = ['ffmpeg', '-v', 'error', '-y', '-i', f'{here}.mp4', *sound[:2], '-t', str(SECONDS), *sound[2:]]
        else:
            command = ['ffmpeg', '-v', 'error', '-y', '-i', f'{here}.mp4', '-t', str(SECONDS), *sound]
        target = FILMS / f'moves-{name}.mp4'
        subprocess.run([*command, '-c:v', 'libx264', '-crf', hard.get(key, hard.get(take, '24')), '-preset', 'medium', '-threads', '6', '-pix_fmt', 'yuv420p', '-movflags', '+faststart', target], check=True)
        info = json.loads(subprocess.run(['ffprobe', '-v', 'error', '-select_streams', 'v', '-show_entries', 'stream=width,height,nb_frames', '-of', 'json', target], capture_output=True, check=True).stdout)['streams'][0]
        assert int(info['nb_frames']) > SECONDS * 60 - 10, f"{key} lost frames and would drift: {info['nb_frames']}. Film it again, alone."
        log = [line.split() for line in pathlib.Path(f'{here}.log.txt').read_text().splitlines()]
        entry = {'src': f'/video/foundations/moves-{name}.mp4', 'still': f'/images/foundations/moves-{name}.jpg', 'picture': '/images/foundations/' + {'film': 'staffs.jpg'}.get(PROGRAMS[take][0], 'stills.jpg'),
                 'seconds': SECONDS, 'width': info['width'], 'height': info['height']}
        def sampled(what, which, per=20):
            own = np.array([(float(t), float(v)) for w, t, n, v in log if w == what and int(n) == which and float(t) <= SECONDS])
            return np.interp(np.arange(SECONDS * per) / per, own[:, 0], own[:, 1])
        at = 0.52
        if take in ('pile', 'stones'):
            rows = sorted({int(n) for w, _, n, _ in log if w == 'level'})
            levels = np.array([sampled('level', n) for n in rows])
            entry['rows'] = [''.join(str(int(round(min(v, 1) * 9))) for v in row) for row in levels]
            total = levels.sum(0)
            at = float(np.argmax(total) / 20 / SECONDS) if take == 'stones' else at
        if take == 'emerge':
            entry['lines'] = [[what, np.round(sampled(what, 0) * 99).astype(int).tolist()] for what in ('dial', 'spread')]
            dial, spread = sampled('dial', 0), sampled('spread', 0)
            at = float(np.argmin(np.abs(dial - 0.45) + np.abs(spread - 0.35)) / 20 / SECONDS)
        if take == 'moments':
            entry['cuts'] = [[round(float(t), 2), int(n), round(float(v), 1)] for w, t, n, v in log if w == 'cut' and float(t) <= SECONDS]
            at = 0.72
        if take == 'paint':
            raw = subprocess.run(['ffmpeg', '-v', 'error', '-i', f'{here}.wav', '-ac', '1', '-ar', '48000', '-f', 'f32le', '-'], capture_output=True, check=True).stdout
            heard = np.abs(np.frombuffer(raw, '<f4')[:SECONDS * 48000])
            loud = heard[:len(heard) // 1200 * 1200].reshape(-1, 1200).max(1)
            entry['left'] = np.round(loud / loud.max() * 99).astype(int).tolist()
            depth = np.clip(sampled('depth', 0), 0, 1)
            entry['lines'] = [['how far back', np.round(depth * 99).astype(int).tolist()]]
            at = float((np.argmax(depth[160:]) + 160) / 20 / SECONDS)
        subprocess.run(['ffmpeg', '-v', 'error', '-y', '-ss', f'{at * SECONDS:.2f}', '-i', target, '-frames:v', '1', '-q:v', '4', IMAGES / f'moves-{name}.jpg'], check=True)
        print(f"{name:18} {info['width']}x{info['height']} {info['nb_frames']} frames, {len(log)} numbers, still at {at * SECONDS:.1f} s, {target.stat().st_size / 1e6:.1f} MB", flush=True)
        return name, entry

    wanted = [key for key in films() if (folder / f'{key}.mp4').exists()]
    with ThreadPoolExecutor(4) as several:
        for name, entry in several.map(one, wanted):
            data[name] = entry
    place.write_text(json.dumps(data, separators=(',', ':')) + '\n')


def figures(material):
    material = pathlib.Path(material)
    faces = sorted((material / 'faces').glob('*.jpg'))
    def load(path, size=512):
        raw = subprocess.run(['ffmpeg', '-v', 'error', '-i', path, '-vf', f'scale={size}:{size}', '-f', 'rawvideo', '-pix_fmt', 'rgb24', '-'], capture_output=True, check=True).stdout
        return np.frombuffer(raw, np.uint8).reshape(size, size, 3).astype(float) / 255
    def save(name, image):
        h, w = image.shape[:2]
        subprocess.run(['ffmpeg', '-v', 'error', '-y', '-f', 'rawvideo', '-pix_fmt', 'rgb24', '-s', f'{w}x{h}', '-i', '-', '-q:v', '3', IMAGES / f'{name}.jpg'], input=(np.clip(image, 0, 1) * 255).astype(np.uint8).tobytes(), check=True)
    stack = np.array([load(f) for f in faces])
    ranked = np.sort(stack, 0)
    for name, rank in (('low', 0), ('middle', (len(faces) - 1) // 2), ('high', len(faces) - 1)):
        save(f'rank-{name}', ranked[rank])
    # Three pictures at levels 0.6, 0.5 and 0.4, put together as texture_array.frag does in each of its modes.
    levels = np.array([0.6, 0.5, 0.4])
    three = [stack[n] for n in (0, len(faces) // 2, len(faces) - 1)]
    lit = np.array([level * layer for level, layer in zip(levels, three)])
    over = np.zeros_like(three[0])
    for level, layer in zip(levels, three):
        over = over * (1 - level) + layer * level
    save('mode-0', lit.sum(0) / levels.sum()); save('mode-1', lit.sum(0)); save('mode-2', lit.max(0)); save('mode-3', over)
    # The album as one sheet, six by three.
    sheet = ['magick', *[part for page in sorted((material / 'actors').glob('*.jpg'))[:18] for part in ('(', str(page), '-resize', '214x240^', '-gravity', 'center', '-extent', '214x240', ')')], 'miff:-']
    pages = subprocess.run(sheet, capture_output=True, check=True).stdout
    joined = subprocess.run(['magick', 'montage', 'miff:-', '-tile', '6x3', '-geometry', '214x240+0+0', 'miff:-'], input=pages, capture_output=True, check=True).stdout
    subprocess.run(['magick', 'miff:-', '-gravity', 'center', '-extent', '1280x720', '-quality', '86', IMAGES / 'stills.jpg'], input=joined, check=True)
    small = material / 'staffs.mp4'
    subprocess.run(['ffmpeg', '-v', 'error', '-y', '-ss', '12', '-i', small, '-frames:v', '1', '-vf', 'scale=1280:720', '-q:v', '3', IMAGES / 'staffs.jpg'], check=True)
    # A wide picture on a square layer, as each fit lands it.
    def magick(name, *steps): subprocess.run(['magick', *map(str, steps), '-quality', '86', IMAGES / f'fit-{name}.jpg'], check=True)
    film = IMAGES / 'staffs.jpg'
    magick('stretch', film, '-resize', '400x400!')
    magick('contain', film, '-resize', '400x400', '-background', 'black', '-gravity', 'center', '-extent', '400x400')
    magick('cover', film, '-resize', '400x400^', '-gravity', 'center', '-extent', '400x400')
    magick('center', film, '-gravity', 'center', '-extent', '400x400')
    magick('tile', '-size', '400x400', '-tile-offset', '+0+0', '(', film, '-resize', '200x', '-write', 'mpr:one', '+delete', ')', 'tile:mpr:one')


def show():
    for key in films():
        print(key)


{'write': write, 'draw': draw, 'figures': figures, 'list': show}[sys.argv[1]](*sys.argv[2:])
