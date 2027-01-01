"""Make the films and strips of lesson 6 of Foundations from the programs and shaders printed on its page.

usage: make.py write <project>   puts every program in the project, with a recording where it listens to the microphone, and a log of its numbers
       make.py list              names every film
       make.py draw <folder>     makes media/video/foundations/ and adds to src/data/foundationsFilms.json, where ONLY=wire makes those that begin so
"""
import json, os, pathlib, re, subprocess, sys
from concurrent.futures import ThreadPoolExecutor
import numpy as np

SITE = pathlib.Path(__file__).resolve().parents[4]
PAGE = SITE / 'src/content/tutorials/sculpting-data/foundations/06-sound-takes-shape.mdx'
IMAGES, FILMS = SITE / 'public/images/foundations', SITE / 'media/video/foundations'
SECONDS = 20
SHARP = 'heard ? std::clamp((sharp + 1.5F) / 8.0F, 0.0F, 1.0F) : 0.0F'
# Each program: what it hears, the text after which its numbers are written down, and the numbers, from 0 to 1.
PROGRAMS = {
    'dance': (None, 'const float left = *lead ? 1.0F : 0.2F;', {'the arms': '(arms - 0.2F) / 2.4F', 'the knees': 'bend / 0.6F'}),
    'pot': ('hulusi', 'wheel->height += (target - wheel->height) * 0.2F;\n        }', {'how high it is': 'wheel->height', 'how sharp it is': SHARP}),
    'skin': ('mridangam', 'estimate_frequency(samples, Config::get_sample_rate(), 0.0, 0.0));', {
        'how high it is': 'loud > 0.01F && pitch > 0.0F ? std::clamp(std::log2(pitch / 110.0F) / 4.0F, 0.0F, 1.0F) : 0.0F', 'how sharp it is': SHARP.replace('heard', 'loud > 0.01F')}),
    'spine': ('moon', ': 0.5F;\n\n', {'how high it is': 'heard ? across : 0.0F', 'how sharp it is': 'heard ? depth : 0.0F', 'how much bass': 'heard ? weight : 0.0F'}),
}
# The same shapes with fewer triangles, drawn as lines, for the picture beside each film.
WIRES = {
    'dance': [('i <= 64', 'i <= 14'), ('i / 64.0F', 'i / 14.0F'), ('round, 64, true', 'round, 12, true')],
    'pot': [('columns = 384', 'columns = 56'), ('rows = 256', 'rows = 40'), ('4.0F + 12.0F *', '1.0F + 2.0F *')],
    'skin': [('size = 256', 'size = 48'), ('-0.02F *', '-0.3F *')],
    'spine': [('points = 240', 'points = 110'), ('sides = 48', 'sides = 10')],
}


def films():
    """Every program of the page as printed, with each of its changes, and as lines."""
    page, found = PAGE.read_text(), {}
    for block in re.findall(r"^  \{ id: '[^\n]*?take: '\w+', changes: \[\n.*?^  \] \},$", page, re.S | re.M):
        name, take = re.match(r"  \{ id: '([^']+)'.*?take: '(\w+)'", block, re.S).groups()
        found[take] = (name, take, [])
        for key, old, new in re.findall(r"\{ take: '([^']+)', from: '(.*?)', to: '(.*?)' \}", block):
            found[key.replace('-', '_')] = (name, take, [(old, new)])
    assert set(PROGRAMS) <= set(found)
    return found | {f'wire_{take}': (found[take][0], take, WIRES[take]) for take in PROGRAMS}


def write(project):
    project, page = pathlib.Path(project), PAGE.read_text()
    (project / 'data/shaders').mkdir(parents=True, exist_ok=True)
    parts, calls = ['''#pragma once
#include "MayaFlux/MayaFlux.hpp"
#include "MayaFlux/IO/Model/ModelExport.hpp"
#include "MayaFlux/WorkflowIncludes.hpp"
#include <fstream>

void settings()
{
    Config::get_global_graphics_config().surface_info.format = Core::GraphicsSurfaceInfo::SurfaceFormat::B8G8R8A8_UNORM;
}

const std::string TAKE = std::getenv("TAKE"), OUT = std::getenv("OUT"), MATERIAL = std::getenv("MATERIAL");
uint32_t film = 0, heard_by = 0;
std::chrono::steady_clock::time_point begun;
std::ofstream numbers;

void note(size_t which, double value)
{
    if (film)
        numbers << std::chrono::duration<double>(std::chrono::steady_clock::now() - begun).count() << ' ' << which << ' ' << value << '\\n';
}

/** What the microphone would hear. */
std::shared_ptr<Buffers::AudioBuffer> listened(const std::string& name)
{
    auto sampler = store(create_sampler(MATERIAL + "/lesson6_" + name + ".wav", 48000 * 60));
    sampler->play_continuous(0, sampler->slice_from_stream().with_looping(true));
    return sampler->get_buffer();
}

void record(const std::shared_ptr<Core::Window>& window)
{
    auto io = get_io_manager();
    numbers.open(OUT + ".log.txt");
    schedule_sequence({ { 1.5, [io, window] { begun = std::chrono::steady_clock::now(); film = io->capture_window(window, OUT + ".mp4", 60.0); heard_by = io->capture_output(OUT + ".wav"); } } }, "film", Vruta::ProcessingToken::FRAME_ACCURATE);
    schedule_sequence({ { 1.5 + %d + 0.3, [io] { io->stop_video_capture(film); io->stop_audio_capture(heard_by); film = 0; numbers.close(); } } }, "stop", Vruta::ProcessingToken::FRAME_ACCURATE);
}
''' % SECONDS], []
    for key, (name, take, changes) in films().items():
        part = re.search(r'<LessonProgram id="' + name + r'">\n(.*?)<Fragment slot="says">', page, re.S)[1]
        code, glsl = (re.search(r'^```' + kind + r'\n(.*?)^```$', part, re.S | re.M)[1] for kind in ('cpp', 'glsl'))
        for old, new in changes:
            assert (code + glsl).count(old) == 1, (key, old, (code + glsl).count(old))
            code, glsl = code.replace(old, new), glsl.replace(old, new)
        (project / f'data/shaders/{key}.frag').write_text(glsl)
        lines = ', .polygon_mode = Portal::Graphics::PolygonMode::LINE' if key.startswith('wire') else ''
        code, n = re.subn(r'"\w+\.frag"', f'"{key}.frag"{lines}', code)
        assert n == 1, key
        code = re.sub(r'#include .*\n\n?', '', code)
        code = re.sub(r'^void settings\(\) \{.*?^\}\n\n', '', code, flags=re.S | re.M)
        hears, after, log = PROGRAMS[take]
        code = code.replace('create_input_listener_buffer(0)', f'listened("{hears}")').replace('create_sampler(48000 * 60)', f'create_sampler(MATERIAL + "/lesson6_{hears}.wav", 48000 * 60)')
        at = code.rindex(after) + len(after) if take == 'spine' else code.index(after) + len(after)
        code = code[:at] + '\n' + ''.join(f'        note({n}, {value});\n' for n, value in enumerate(log.values())) + code[at:]
        end = code.rstrip().rindex('}')
        parts.append(f'namespace {key} {{\n{code[:end]}    record(window);\n}}\n}}\n')
        calls.append(f'    if (TAKE == "{key}") {key}::compose();\n')
    (project / 'src/user_project.hpp').write_text('\n'.join(parts + ['void compose()\n{\n' + ''.join(calls) + '}\n']))


def draw(folder):
    folder = pathlib.Path(folder)
    place = SITE / 'src/data/foundationsFilms.json'
    data = json.loads(place.read_text())

    def one(key):
        _, take, _ = films()[key]
        here, name = folder / key, key.replace('_', '-')
        if key.startswith('wire'):
            # Nearer, with thicker and brighter lines, since it is shown small.
            at, crop = {'dance': (9, '960:600:160:120'), 'pot': (18, '1120:700:80:50'), 'skin': (11, '1180:737:50:63'), 'spine': (13, '480:300:500:360')}[take]
            frame = subprocess.run(['ffmpeg', '-v', 'error', '-ss', str(at), '-i', f'{here}.mp4', '-frames:v', '1', '-vf', f'crop={crop},scale=1280:800', '-f', 'image2pipe', '-c:v', 'png', '-'], capture_output=True, check=True).stdout
            subprocess.run(['magick', 'png:-', '-morphology', 'Dilate', 'Diamond:1', '-brightness-contrast', '12x28', '-quality', '88', IMAGES / f'{name}.jpg'], input=frame, check=True)
            return name, None
        target = FILMS / f'moves-{name}.mp4'
        subprocess.run(['ffmpeg', '-v', 'error', '-y', '-i', f'{here}.mp4', '-i', f'{here}.wav', '-t', str(SECONDS), '-c:v', 'libx264', '-crf', '22', '-preset', 'medium', '-threads', '6', '-pix_fmt', 'yuv420p',
                        *(['-af', 'volume=0.55'] if take == 'dance' else ['-af', 'pan=stereo|c0=c0|c1=c0']), '-c:a', 'aac', '-b:a', '160k', '-movflags', '+faststart', target], check=True)
        info = json.loads(subprocess.run(['ffprobe', '-v', 'error', '-select_streams', 'v', '-show_entries', 'stream=width,height,nb_frames', '-of', 'json', target], capture_output=True, check=True).stdout)['streams'][0]
        assert int(info['nb_frames']) > SECONDS * 60 - 10, f"{key} lost frames and would drift: {info['nb_frames']}. Film it again, alone."
        raw = subprocess.run(['ffmpeg', '-v', 'error', '-i', f'{here}.wav', '-ac', '1', '-ar', '48000', '-f', 'f32le', '-'], capture_output=True, check=True).stdout
        sound = np.abs(np.frombuffer(raw, '<f4')[:SECONDS * 48000])
        loud = sound[:len(sound) // 1200 * 1200].reshape(-1, 1200).max(1)
        assert loud[:200].max() > 0.05, f'{key} begins silent. Film it again, alone.'
        log = np.array([[float(x) for x in line.split()] for line in pathlib.Path(f'{here}.log.txt').read_text().splitlines()])
        at = np.arange(SECONDS * 20) / 20
        lines = [[what, np.round(np.clip(np.interp(at, *log[log[:, 1] == n][:, [0, 2]].T), 0, 1) * 99).astype(int).tolist()] for n, what in enumerate(PROGRAMS[take][2])]
        still = {'dance_fast': 3.1, 'dance_arms': 5.1, 'dance_lazy': 2.3, 'dance_ring': 12.2, 'dance_bounce': 14.1, 'dance_high': 4.55}.get(key, {'dance': 8.3, 'pot': 18, 'skin': 8, 'spine': 13}[take])
        subprocess.run(['ffmpeg', '-v', 'error', '-y', '-ss', str(still), '-i', target, '-frames:v', '1', '-q:v', '3', IMAGES / f'moves-{name}.jpg'], check=True)
        print(f"{name:14} {info['nb_frames']} frames, peak {loud.max():.2f}, {target.stat().st_size / 1e6:.1f} MB", flush=True)
        return name, {'src': f'/video/foundations/moves-{name}.mp4', 'still': f'/images/foundations/moves-{name}.jpg', 'picture': f'/images/foundations/wire-{take}.jpg', 'seconds': SECONDS,
                      'width': info['width'], 'height': info['height'], 'left': np.round(loud / loud.max() * 99).astype(int).tolist(), 'lines': lines}

    with ThreadPoolExecutor(4) as several:
        made = [*several.map(one, [key for key in films() if key.startswith(os.environ.get('ONLY', '')) and (folder / f'{key}.mp4').exists()])]
    data |= {name: entry for name, entry in made if entry}
    place.write_text(json.dumps(data, separators=(',', ':')) + '\n')


def show():
    print('\n'.join(films()))


{'write': write, 'draw': draw, 'list': show}[sys.argv[1]](*sys.argv[2:])
