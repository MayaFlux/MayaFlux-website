"""Make the films and the strips of lesson 4 of Foundations from the programs and shaders printed on its page.

usage: make.py write <project>   puts every program in the project's src/user_project.hpp and every shader in its data/shaders
       make.py list              names every film
       make.py figures <material>         draws what the explanations say, with their own formulas
       make.py draw <folder> <material>   makes media/video/foundations/, public/images/foundations/ and src/data/foundationsFilms.json
"""
import json, pathlib, re, subprocess, sys
from concurrent.futures import ThreadPoolExecutor
import numpy as np

SITE = pathlib.Path(__file__).resolve().parents[4]
PAGE = SITE / 'src/content/tutorials/sculpting-data/foundations/04-sound-moves-the-picture.mdx'
SECONDS = 15
# Each film: the heading of its program, its shader, the picture, the sound, and what is changed, in the program or in the shader.
WEATHER = 'Loudness as Weather'
# Where every line of the picture moves, a film is many times larger.
HARD = {'rows': '33', 'ears': '33', 'red_tight': '30'}
FILMS = {
    'rows': ('Rows of Sound', 'audio_rows', 'ikat', 'voice', None),
    'weather': (WEATHER, 'ripple', 'ikat', 'drums', None),
    'splash': ('Throw the Paint', 'splash', 'puppet', '', None),
    'splash_slabs': ('Throw the Paint', 'splash', 'puppet', '', ('grid = 32.0', 'grid = 10.0')),
    'splash_spatter': ('Throw the Paint', 'splash', 'puppet', '', ('grid = 32.0', 'grid = 120.0')),
    'splash_near': ('Throw the Paint', 'splash', 'puppet', '', ('level * 6.0', 'level * 2.0')),
    'splash_many': ('Throw the Paint', 'splash', 'puppet', '', ('drop < 18', 'drop < 24')),
    'splash_even': ('Throw the Paint', 'splash', 'puppet', '', ('gap *= 1.2', 'gap *= 1.0')),
    'splash_damped': ('Throw the Paint', 'splash', 'puppet', '', ('.damping = 0.996', '.damping = 0.9')),
    'red': (WEATHER, 'red_room', 'ikat', 'barge', None),
    'red_easy': (WEATHER, 'red_room', 'ikat', 'barge', ('level * 4.0', 'level * 10.0')),
    'red_broad': (WEATHER, 'red_room', 'ikat', 'barge', ('uv.y * 10.0', 'uv.y * 3.0')),
    'red_tight': (WEATHER, 'red_room', 'ikat', 'barge', ('uv.y * 10.0', 'uv.y * 40.0')),
    'ears': ('Left Ear, Right Ear', 'two_axes', 'puppet', 'duet', None),
}


def write(project):
    project, page = pathlib.Path(project), PAGE.read_text()
    shaders = project / 'data/shaders'
    shaders.mkdir(parents=True, exist_ok=True)
    parts, calls = ['''#pragma once
#include "MayaFlux/MayaFlux.hpp"

void settings() { }

const std::string SOUND = std::getenv("SOUND"), PICTURE = std::getenv("PICTURE"), TAKE = std::getenv("TAKE"), OUT = std::getenv("OUT");
uint32_t film = 0, heard = 0;

/** Films the window and what is heard, from a second and a half on. */
void record(const std::shared_ptr<Core::Window>& window)
{
    auto io = get_io_manager();
    schedule_sequence({ { 1.5, [io, window] { film = io->capture_window(window, OUT + ".mp4", 60.0); heard = io->capture_output(OUT + ".wav"); } } }, "film", Vruta::ProcessingToken::FRAME_ACCURATE);
    schedule_sequence({ { 1.5 + %d + 0.3, [io] { io->stop_video_capture(film); io->stop_audio_capture(heard); } } }, "stop", Vruta::ProcessingToken::FRAME_ACCURATE);
}
''' % SECONDS], []
    for name, (heading, shader, _, _, change) in FILMS.items():
        code = re.search(r'^### ' + re.escape(heading) + r'$.*?^```cpp\n(.*?)^```$', page, re.M | re.S)[1]
        glsl = re.search(r'`data/shaders/' + shader + r'\.frag`"\}>\n\n```glsl\n(.*?)^```$', page, re.M | re.S)[1]
        if change:
            assert (code + glsl).count(change[0]) == 1, (name, change, (code + glsl).count(change[0]))
            code, glsl = code.replace(*change), glsl.replace(*change)
        (shaders / f'{name}.frag').write_text(glsl)
        code = re.sub(r'"\w+\.frag"', f'"{name}.frag"', code)
        code = code.replace('read_image(photograph)', 'read_image(PICTURE, photograph)').replace('create_sampler()', 'create_sampler(SOUND)').replace('create_samplers(', 'create_samplers(SOUND, ')
        more = ''
        if heading == 'Throw the Paint':
            # The film clicks by itself, and its chances are the same each time.
            code, n = re.subn(r'on_mouse_pressed\(window, IO::MouseButtons::Left, (\[.*?\n    \})\);', r'const auto press = \1;', code, flags=re.S)
            assert n == 1
            more = '''    for (const auto& [at, x, y] : std::vector<std::tuple<double, double, double>> { { 2.3, 300.0, 260.0 }, { 6.9, 1010.0, 430.0 }, { 11.5, 620.0, 300.0 } })
        schedule_sequence({ { at, [press, x, y] { press(x, y); } } }, std::format("press{}", at));
'''
        end = code.rstrip().rindex('}')
        parts.append(f'namespace {name} {{\n{code[:end]}{more}    record(window);\n}}\n}}\n')
        calls.append(f'    if (TAKE == "{name}") {name}::compose();\n')
    parts.append('void compose()\n{\n' + ''.join(calls) + '}\n')
    (project / 'src/user_project.hpp').write_text('\n'.join(parts))


def frames(path, w, h):
    raw = subprocess.run(['ffmpeg', '-v', 'error', '-i', path, '-vf', f'scale={w}:{h}', '-f', 'rawvideo', '-pix_fmt', 'rgb24', '-'], capture_output=True, check=True).stdout
    return np.frombuffer(raw, np.uint8).reshape(-1, h, w, 3).astype(float) / 255


def draw(folder, material):
    folder, material = pathlib.Path(folder), pathlib.Path(material)
    films, stills = SITE / 'media/video/foundations', SITE / 'public/images/foundations'
    films.mkdir(parents=True, exist_ok=True)
    stills.mkdir(parents=True, exist_ok=True)
    data = {}
    for picture in {picture for _, _, picture, _, _ in FILMS.values()}:
        subprocess.run(['ffmpeg', '-v', 'error', '-y', '-i', material / f'{picture}.png', '-vf', 'scale=1280:720', '-q:v', '4', stills / f'{picture}.jpg'], check=True)
    def one(name):
        _, _, picture, sound, _ = FILMS[name]
        here, key = folder / name, name.replace('_', '-')
        raw = subprocess.run(['ffmpeg', '-v', 'error', '-i', f'{here}.wav', '-ac', '2', '-ar', '48000', '-f', 'f32le', '-'], capture_output=True, check=True).stdout
        heard = np.frombuffer(raw, '<f4').reshape(-1, 2)[:SECONDS * 48000]
        both = np.abs(heard[:, 1]).max() < 0.001
        assert np.abs(heard).max() > 0.02, f'{name} is silent'
        subprocess.run(['ffmpeg', '-v', 'error', '-y', '-i', f'{here}.mp4', '-i', f'{here}.wav', '-t', str(SECONDS), *(['-af', 'pan=stereo|c0=c0|c1=c0'] if both else []),
                        '-c:v', 'libx264', '-crf', HARD.get(name, '25'), '-preset', 'medium', '-threads', '6', '-pix_fmt', 'yuv420p', '-c:a', 'aac', '-b:a', '160k', '-movflags', '+faststart', films / f'moves-{key}.mp4'], check=True)
        # How far the picture is from how it rests when it is quiet, sixty times a second, and how loud each ear is.
        seen = frames(films / f'moves-{key}.mp4', 96, 54)
        assert len(seen) > SECONDS * 60 - 8, f'{name} lost frames and would drift from its sound: {len(seen)}. Film it again, alone.'
        quiet = np.abs(heard[:len(seen) * 800]).reshape(-1, 800, 2).mean((1, 2))
        still = np.median(seen[:len(quiet)][np.argsort(quiet)[:12]], 0)
        calm = np.abs(seen - still).mean((1, 2, 3))
        moved = np.clip(calm - np.percentile(calm, 2), 0, None)
        step = 48000 // 40
        loud = np.abs(heard[:len(heard) // step * step].reshape(-1, step, 2)).max(1)
        level = np.abs(heard[:len(moved) * 800].reshape(-1, 800, 2)).mean((1, 2)) if len(heard) >= len(moved) * 800 else np.zeros(1)
        alike = np.corrcoef(level[10:], moved[10:len(level)])[0, 1] if len(level) > 1 else 0
        wild = int(np.argsort(moved[30:-30])[int(len(moved[30:-30]) * 0.93)]) + 30
        subprocess.run(['ffmpeg', '-v', 'error', '-y', '-ss', f'{wild / 60:.3f}', '-i', films / f'moves-{key}.mp4', '-frames:v', '1', '-q:v', '4', stills / f'moves-{key}.jpg'], check=True)
        top = loud.max()
        data[key] = {'src': f'/video/foundations/moves-{key}.mp4', 'still': f'/images/foundations/moves-{key}.jpg', 'picture': f'/images/foundations/{picture}.jpg', 'seconds': SECONDS,
                     'left': np.round(loud[:, 0] / top * 99).astype(int).tolist(), **({} if both or np.allclose(loud[:, 0], loud[:, 1], atol=0.02) else {'right': np.round(loud[:, 1] / top * 99).astype(int).tolist()}),
                     **({'clicks': [0.8, 5.4, 10.0]} if picture == 'puppet' and not sound else {}),
                     'moved': np.round(moved[::2] / max(moved.max(), 1e-6) * 99).astype(int).tolist()}
        print(f'{key:16} {len(seen)} frames, peak {np.abs(heard).max():.2f}, moves most {moved.max():.3f}, as the sound does {alike:.2f}, {(films / f"moves-{key}.mp4").stat().st_size / 1e6:.1f} MB', flush=True)

    with ThreadPoolExecutor(4) as several:
        list(several.map(one, FILMS))
    # The films of the other lessons stay as they are.
    place = SITE / 'src/data/foundationsFilms.json'
    kept = json.loads(place.read_text()) if place.exists() else {}
    kept |= {name.replace('_', '-'): data[name.replace('_', '-')] for name in FILMS}
    place.write_text(json.dumps(kept, separators=(',', ':')) + '\n')


def figures(material):
    """One block of the voice, read by the shaders of the explanations on the silk, and three pictures blended by their weights."""
    material, out = pathlib.Path(material), SITE / 'public/images/foundations'
    W, H = 960, 540
    load = lambda name, crop='': np.frombuffer(subprocess.run(['ffmpeg', '-v', 'error', '-i', material / f'{name}.png', '-vf', f'{crop}scale={W}:{H}' if not crop else f'{crop}scale=512:512',
                                                               '-f', 'rawvideo', '-pix_fmt', 'rgb24', '-'], capture_output=True, check=True).stdout, np.uint8).reshape((H, W, 3) if not crop else (512, 512, 3))
    def save(name, image):
        h, w = image.shape[:2]
        subprocess.run(['ffmpeg', '-v', 'error', '-y', '-f', 'rawvideo', '-pix_fmt', 'rgb24', '-s', f'{w}x{h}', '-i', '-', '-q:v', '4', out / f'{name}.jpg'], input=image.astype(np.uint8).tobytes(), check=True)
    silk = load('ikat')
    y, x = np.mgrid[0:H, 0:W]
    u, v = (x + 0.5) / W, (y + 0.5) / H
    def read(u, v): return silk[(np.floor(v * H).astype(int)) % H, (np.floor(u * W).astype(int)) % W]
    raw = subprocess.run(['ffmpeg', '-v', 'error', '-i', material / 'lesson4_voice.wav', '-ac', '1', '-f', 'f32le', '-'], capture_output=True, check=True).stdout
    voice = np.frombuffer(raw, '<f4')
    blocks = voice[:len(voice) // 512 * 512].reshape(-1, 512)
    samples = blocks[int(np.argsort((blocks ** 2).mean(1))[int(len(blocks) * 0.93)])]
    n = 512
    save('reads-plain', read(u, v))
    save('reads-aside', read(u + 0.2, v))
    by_row = read(u + samples[np.clip((v * n).astype(int), 0, n - 1)] * 0.25, v)
    shift = sum(samples[i * (n // 8)] * np.sin(v * (i + 1) * 3.14159 + i) for i in range(8))
    by_strength = read(u + shift * 0.25, v)
    fract = lambda a: a - np.floor(a)
    def hash21(a, b):
        a, b = fract(a * 123.34), fract(b * 456.21)
        d = a * (a + 45.32) + b * (b + 45.32)
        return fract((a + d) * (b + d))
    energy = np.abs(samples).mean() * 4
    grid = 4 + 10 * np.clip(energy, 0, 1)
    cu, cv = np.floor(u * grid), np.floor(v * grid)
    strong = samples[(hash21(cu + 3, cv + 3) * (n - 1)).astype(int)]
    by_cell = read(u + (hash21(cu, cv) * 2 - 1) * (0.02 + np.abs(strong) * 0.12 * 4), v + (hash21(cu + 17, cv + 17) * 2 - 1) * (0.02 + np.abs(strong) * 0.12 * 4))
    save('reads-row', by_row); save('reads-strength', by_strength); save('reads-cell', by_cell)
    third = W // 3
    save('reads-three', np.concatenate([by_row[:, :third], by_strength[:, third:2 * third], by_cell[:, 2 * third:]], 1))
    layers = [load(name, 'crop=512:512:%d:%d,' % at) for name, at in (('ikat', (760, 300)), ('flowers', (560, 260)), ('puppet', (380, 120)))]
    weights = np.array([1.0, 0.2, 0.6])
    for name, layer in zip('abc', layers):
        save(f'blend-{name}', layer)
    save('blend', sum(w * layer.astype(float) for w, layer in zip(weights / weights.sum(), layers)))
    # The same block as a list, and as one number.
    points = ' '.join(f'{6 + i / (n - 1) * 300:.1f},{60 - s / np.abs(samples).max() * 50:.1f}' for i, s in enumerate(samples[::2].repeat(1)) for i in [i * 2])
    level = np.abs(samples).mean() / np.abs(samples).max() * 100
    (out / 'block-two-ways.svg').write_text(f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 400 225"><g transform="translate(0 52)"><polyline points="{points}" fill="none" stroke="#e87be0" stroke-width="1.6"/>'
                                            f'<rect x="346" y="{110 - level:.1f}" width="34" height="{level:.1f}" fill="#4fd0b0"/><path d="M340 110.5H386" stroke="#8b8d95"/></g></svg>\n')


def show():
    for name, (_, _, picture, sound, _) in FILMS.items():
        print(name, picture, sound or 'voice')


{'write': write, 'draw': draw, 'figures': figures, 'list': show}[sys.argv[1]](*sys.argv[2:])
