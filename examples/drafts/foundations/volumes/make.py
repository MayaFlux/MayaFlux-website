"""Make the films and strips of lesson 7 of Foundations from the programs and shaders printed on its page.

usage: make.py write <project>   puts every program in the project, with a hand that plays by itself, and a log of its numbers
       make.py list              names every film
       make.py figures <folder>  draws what the explanations say, and the boxes cut into slices, from what the programs wrote down
       make.py draw <folder>     makes media/video/foundations/ and adds to src/data/foundationsFilms.json
"""
import json, os, pathlib, re, subprocess, sys
from concurrent.futures import ThreadPoolExecutor
import numpy as np

SITE = pathlib.Path(__file__).resolve().parents[4]
PAGE = SITE / 'src/content/tutorials/sculpting-data/foundations/07-simulations-you-play.mdx'
IMAGES, FILMS = SITE / 'public/images/foundations', SITE / 'media/video/foundations'
SECONDS = 20
# Each program: the text after which its numbers are written down, the numbers from 0 to 1, and the field that is cut into slices, with when.
PROGRAMS = {
    'file': ('soot->set_rate(2.4F * kick);', {'what the sound adds': 'kick'}, ('density', 0.3)),
    'hands': ('e.soot->set_rate(static_cast<float>(slots[6].level));', {'the heat': 'slots[5].level / 12.0', 'how full the box is': 'slots[4].level * 2.5'}, ('temperature', 7.2)),
    'start': (None, {'how much smoke is left': ''}, ('density', 0.3)),
}
STILLS = {'file': 1.2, 'file_early': 4.5, 'file_hot': 18.6, 'start_thick': 5, 'file_lasting': 9, 'file_thick': 6, 'hands': 6.6, 'hands_unfed': 6.1, 'start': 1.2}


HAND = '''
    // What a hand would do.
    auto& now = make_persistent(-1.5);
    schedule_metro(1.0 / 60.0, [&hand, &now]() {
        const double t = now += 1.0 / 60.0;
        const auto f = static_cast<float>(t);
        hand.down = (t > 4.0 && t < 8.0) || (t > 14.5 && t < 18.0);
        if (hand.down)
            hand.at = glm::vec3(0.62F * std::sin(f * 2.3F), 0.1F + 0.5F * std::sin(f * 3.1F), 0.0F);
        hand.smoke = t > 10.0 && t < 12.0;
        if (hand.smoke)
            hand.at = glm::vec3(-0.5F + 0.4F * (f - 10.0F), -0.3F, 0.0F);
        if (std::abs(t - 9.0) < 0.009 || std::abs(t - 13.3) < 0.009)
            hand.burst = 1.0F;
    }, "hand", Vruta::ProcessingToken::FRAME_ACCURATE);
'''


def films():
    """Every program of the page as printed, and with each of its changes."""
    page, found = PAGE.read_text(), {}
    for block in re.findall(r"^  \{ id: '[^\n]*?take: '\w+', changes: \[\n.*?^  \] \},$", page, re.S | re.M):
        name, take = re.match(r"  \{ id: '([^']+)'.*?take: '(\w+)'", block, re.S).groups()
        found[take] = (name, take, [])
        for key, old, new in re.findall(r"\{ take: '([^']+)', from: '(.*?)', to: '(.*?)' \}", block):
            found[key.replace('-', '_')] = (name, take, [(old, new)])
    assert set(PROGRAMS) <= set(found)
    return found


def write(project):
    project, page = pathlib.Path(project), PAGE.read_text()
    (project / 'data/shaders').mkdir(parents=True, exist_ok=True)
    parts, calls = ['''#pragma once
#include "MayaFlux/MayaFlux.hpp"
#include "MayaFlux/SimulationIncludes.hpp"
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

/** What is in a field at a moment of the film, with how many cells it has each way. */
void keep(const std::shared_ptr<Buffers::VolumeGridBuffer>& volume, const std::string& name, double at)
{
    schedule_sequence({ { 1.5 + at, [volume, name] {
        const auto cells = volume->get_lattice().resolution;
        std::vector<char> data(volume->get_lattice().cell_count() * volume->get_field_stride(name));
        volume->read_field(name, data.data(), data.size());
        std::ofstream file(OUT + "." + name, std::ios::binary);
        file.write(reinterpret_cast<const char*>(&cells), sizeof(cells));
        file.write(data.data(), static_cast<std::streamsize>(data.size()));
    } } }, "keep" + name, Vruta::ProcessingToken::FRAME_ACCURATE);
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
        code = '\n'.join(re.findall(r'^```cpp\n(.*?)^```$', part, re.S | re.M))
        for old, new in changes:
            assert code.count(old) == 1, (key, old, code.count(old))
            code = code.replace(old, new)
        code = re.sub(r'#include .*\n\n?', '', code)
        code = re.sub(r'^void settings\(\) \{.*?^\}\n\n', '', code, flags=re.S | re.M).replace('read_volume()', 'read_volume(MATERIAL + "/fire.vdb")')
        after, log, (field, when) = PROGRAMS[take]
        if after:
            at = code.index(after) + len(after)
            code = code[:at] + '\n' + ''.join(f'        note({n}, {value});\n' for n, value in enumerate(log.values())) + code[at:]
        window, volume = ('e.window', 'e.volume') if take == 'hands' else ('window', 'volume')
        more = f'    keep({volume}, "{field}", {when});\n'
        if take == 'hands':
            more += HAND
        if take == 'start':
            more += '''    keep(volume, "velocity", 0.3);
    schedule_metro(0.5, [volume]() {
        static std::vector<float> cells(volume->get_lattice().cell_count());
        volume->read_field("density", cells.data(), cells.size() * sizeof(float));
        note(0, std::accumulate(cells.begin(), cells.end(), 0.0) / static_cast<double>(cells.size()) / 0.1);
    }, "left", Vruta::ProcessingToken::FRAME_ACCURATE);
'''
        end = code.rstrip().rindex('}')
        parts.append(f'namespace {key} {{\n{code[:end]}{more}    record({window});\n}}\n}}\n')
        calls.append(f'    if (TAKE == "{key}") {key}::compose();\n')
    (project / 'src/user_project.hpp').write_text('\n'.join(parts + ['void compose()\n{\n' + ''.join(calls) + '}\n']))


def draw(folder):
    folder = pathlib.Path(folder)
    place = SITE / 'src/data/foundationsFilms.json'
    data = json.loads(place.read_text())

    def one(key):
        _, take, _ = films()[key]
        here, name = folder / key, key.replace('_', '-')
        target = FILMS / f'moves-{name}.mp4'
        # A big volume is drawn fewer than sixty times a second, and the film has each picture at its own time.
        span = lambda path: float(subprocess.run(['ffprobe', '-v', 'error', '-show_entries', 'format=duration', '-of', 'csv=p=0', path], capture_output=True, text=True, check=True).stdout)
        drawn = span(f'{here}.mp4') / span(f'{here}.wav')
        quiet = take == 'start'
        subprocess.run(['ffmpeg', '-v', 'error', '-y', '-i', f'{here}.mp4', *([] if quiet else ['-i', f'{here}.wav']), '-vf', f'setpts=PTS/{drawn},scale=1280:720', '-r', '60', '-t', str(SECONDS), '-c:v', 'libx264', '-crf', '20',
                        '-preset', 'medium', '-threads', '6', '-pix_fmt', 'yuv420p', *(['-an'] if quiet else ['-c:a', 'aac', '-b:a', '160k']), '-movflags', '+faststart', target], check=True)
        info = json.loads(subprocess.run(['ffprobe', '-v', 'error', '-select_streams', 'v', '-show_entries', 'stream=width,height,nb_frames', '-of', 'json', target], capture_output=True, check=True).stdout)['streams'][0]
        raw = subprocess.run(['ffmpeg', '-v', 'error', '-i', f'{here}.wav', '-ac', '1', '-ar', '48000', '-f', 'f32le', '-'], capture_output=True, check=True).stdout
        sound = np.abs(np.frombuffer(raw, '<f4')[:SECONDS * 48000])
        loud = sound[:len(sound) // 1200 * 1200].reshape(-1, 1200).max(1)
        log = np.array([[float(x) for x in line.split()] for line in pathlib.Path(f'{here}.log.txt').read_text().splitlines()])
        at = np.arange(SECONDS * 20) / 20
        lines = [[what, np.round(np.clip(np.interp(at, *log[log[:, 1] == n][:, [0, 2]].T), 0, 1) * 99).astype(int).tolist()] for n, what in enumerate(PROGRAMS[take][1])]
        still = STILLS.get(key, STILLS[take])
        subprocess.run(['ffmpeg', '-v', 'error', '-y', '-ss', str(still), '-i', target, '-frames:v', '1', '-q:v', '3', IMAGES / f'moves-{name}.jpg'], check=True)
        print(f"{name:14} {info['nb_frames']} frames, {drawn * 60:.0f} drawn a second, peak {loud.max():.2f}, {target.stat().st_size / 1e6:.1f} MB", flush=True)
        return name, {'src': f'/video/foundations/moves-{name}.mp4', 'still': f'/images/foundations/moves-{name}.jpg', 'picture': f'/images/foundations/cut-{take}.jpg', 'seconds': SECONDS,
                      'width': info['width'], 'height': info['height'], **({} if quiet else {'left': np.round(loud / loud.max() * 99).astype(int).tolist()}), 'lines': lines}

    with ThreadPoolExecutor(4) as several:
        made = [*several.map(one, [key for key in films() if key.startswith(os.environ.get('ONLY', '')) and (folder / f'{key}.mp4').exists()])]
    data |= {name: entry for name, entry in made if entry}
    place.write_text(json.dumps(data, separators=(',', ':')) + '\n')


FIRE = np.array([[0.03, 0.03, 0.06], [0.45, 0.05, 0.01], [0.95, 0.35, 0.05], [1.0, 0.8, 0.35], [1.0, 1.0, 0.85]])
SMOKE = np.array([[0.05, 0.06, 0.12], [0.15, 0.28, 0.62], [0.55, 0.62, 0.9], [1.0, 0.75, 0.5]])


def coloured(values, ramp):
    at = np.clip(values, 0, 1) * (len(ramp) - 1)
    low = np.minimum(at.astype(int), len(ramp) - 2)
    return ramp[low] + (ramp[low + 1] - ramp[low]) * (at - low)[..., None]


def save(name, image, wide=None):
    h, w = image.shape[:2]
    subprocess.run(['magick', '-size', f'{w}x{h}', '-depth', '8', 'rgb:-', *(['-filter', 'Mitchell', '-resize', f'{wide}x'] if wide else []), '-quality', '88', IMAGES / f'{name}.jpg'],
                   input=(np.clip(image, 0, 1) * 255).astype(np.uint8).tobytes(), check=True)


def flow(steps=150, n=128, viscosity=0.0, jacobi=50, walls=True, solid=None, keep=0.995, smoke=0.999, rise=3.0, weigh=0.25, pace=1.0, centre=(0.5, 0.12), radius=0.06, rate=1.0, hard=False):
    """The same stages as the flow of a volume, on a sheet: carried along, pushed by heat, smoothed, made incompressible. Answers how hot each cell is."""
    from scipy.ndimage import map_coordinates, gaussian_filter
    y, x = np.mgrid[0:n, 0:n].astype(float)
    u, v, heat, soot = (np.zeros((n, n)) for _ in range(4))
    away = np.hypot(x / n - centre[0], y / n - centre[1]) / radius
    source = (away < 1).astype(float) if hard else np.exp(-away ** 2 * 2)
    carry = lambda f, dt: map_coordinates(f, [y - v * dt, x - u * dt], order=1, mode='constant' if not walls else 'nearest')
    blocked = solid(x / n, y / n) if solid else np.zeros((n, n), bool)
    for step in range(steps):
        dt = pace
        u, v = carry(u, dt), carry(v, dt)
        v = v + dt * (rise * heat - weigh * soot) * 0.05
        u = u + 0.02 * source * np.sin(step * 0.13)
        if viscosity:
            u, v = gaussian_filter(u, viscosity), gaussian_filter(v, viscosity)
        u[blocked] = v[blocked] = 0
        if walls:
            u[:, [0, -1]] = 0; v[[0, -1]] = 0
        div = 0.5 * (np.roll(u, -1, 1) - np.roll(u, 1, 1) + np.roll(v, -1, 0) - np.roll(v, 1, 0))
        p = np.zeros((n, n))
        for _ in range(jacobi):
            p = 0.25 * (np.roll(p, 1, 0) + np.roll(p, -1, 0) + np.roll(p, 1, 1) + np.roll(p, -1, 1) - div)
        u, v = u - 0.5 * (np.roll(p, -1, 1) - np.roll(p, 1, 1)), v - 0.5 * (np.roll(p, -1, 0) - np.roll(p, 1, 0))
        heat, soot = carry(heat, dt) * keep + 0.06 * rate * dt * source, carry(soot, dt) * smoke + 0.04 * rate * dt * source
        heat[blocked] = soot[blocked] = 0
    return np.where(blocked, -1, heat)[::-1]


def figures(folder):
    folder = pathlib.Path(folder)
    def read(name, kind='<f4', each=1):
        data = (folder / name).read_bytes()
        nx, ny, nz = np.frombuffer(data[:12], '<u4')
        return np.frombuffer(data[12:], kind).reshape((nz, ny, nx) if each == 1 else (nz, ny, nx, each))
    # A box cut into twelve, from the front to the back.
    def cut(name, field, ramp, most):
        nz, ny, nx = field.shape
        slices = [coloured(field[int((k + 0.5) / 12 * nz)][::-1] / most, ramp) for k in range(12)]
        size = 200
        rows = []
        for row in (slices[:6], slices[6:]):
            cells = []
            for one in row:
                h = min(size * 1.7, size * ny / nx); w = h * nx / ny
                raw = subprocess.run(['magick', '-size', f'{nx}x{ny}', '-depth', '8', 'rgb:-', '-resize', f'{w:.0f}x{h:.0f}!', '-background', '#08090f', '-gravity', 'center', '-extent', '210x355', 'rgb:-'],
                                     input=(one * 255).astype(np.uint8).tobytes(), capture_output=True, check=True).stdout
                cells.append(np.frombuffer(raw, np.uint8).reshape(355, 210, 3) / 255)
            rows.append(np.concatenate(cells, 1))
        save(name, np.concatenate(rows))
    fire, hands, start, air = read('file.density'), read('hands.temperature'), read('start.density'), read('start.velocity', each=4)
    cut('cut-file', fire, FIRE, np.percentile(fire, 99.6)); cut('cut-hands', hands, FIRE, np.percentile(hands, 99.7) * 1.1); cut('cut-start', start, SMOKE, 0.8)
    # One sheet of the fire as it is: a number in every cell.
    nz, ny, nx = fire.shape
    sheet = fire[nz // 2][::-1][int(ny * 0.55):int(ny * 0.55) + 84, 10:150:1]
    few = np.array([[sheet[j * 7:j * 7 + 7, i * 7:i * 7 + 7].mean() for i in range(20)] for j in range(12)]); few /= few.max()
    save('box-numbers', np.kron(coloured(few, FIRE), np.ones((36, 36, 1))) * (1 - 0.75 * np.kron(np.ones((12, 20)), np.pad(np.zeros((35, 35)), (0, 1), constant_values=1))[..., None]))
    nz, ny, nx = start.shape
    def arrows(name, field, behind):
        mid, step = field.shape[0] // 2, 12
        lines, w, h = [], 720, 432
        fast = np.hypot(field[mid, ..., 0], field[mid, ..., 1]).max()
        for j in range(6, ny, step):
            for i in range(6, nx, step):
                du, dv = field[mid, j, i, 0] / fast * 30, field[mid, j, i, 1] / fast * 30
                x, y = i / nx * w, h - j / ny * h
                c = '#%02x%02x%02x' % tuple(int(255 * q) for q in coloured(np.array(0.25 + 0.75 * min(1, np.hypot(du, dv) / 26)), SMOKE))
                lines.append(f'<path d="M{x - du / 2:.1f} {y + dv / 2:.1f}l{du:.1f} {-dv:.1f}" stroke="{c}" stroke-width="2.4" stroke-linecap="round"/><circle cx="{x + du / 2:.1f}" cy="{y - dv / 2:.1f}" r="3.2" fill="{c}"/>')
        svg = f'<svg xmlns="http://www.w3.org/2000/svg" width="{w}" height="{h}"><rect width="100%" height="100%" fill="#08090f"/>{"".join(lines)}</svg>'
        subprocess.run(['magick', 'svg:-', '-quality', '88', IMAGES / f'{name}.jpg'], input=svg.encode(), check=True)
    arrows('box-air', air, start)
    subprocess.run(['magick', IMAGES / 'moves-hands.jpg', '-resize', '720x', '-gravity', 'center', '-extent', '720x405', '-quality', '88', IMAGES / 'box-seen.jpg'], check=True)
    q = (np.mgrid[0:90, 0:150][::-1].transpose(1, 2, 0) - [75, 45]) / 45
    save('seed-ball', coloured(np.exp(-(q ** 2).sum(-1) / 0.12), SMOKE), 720)
    turn = np.zeros((3, 90, 160, 4)); g = np.mgrid[0:90, 0:160].astype(float)
    turn[..., 0], turn[..., 1] = -(g[0] - 45) / 45, (g[1] - 80) / 45
    nx, ny = 160, 90
    arrows('seed-turn', turn, None)
    # Each setting of the flow, less of it at the left and more of it at the right.
    pair = lambda name, a, b, most=1.0: save(name, np.concatenate([coloured(one / most, FIRE) * (1 if one is None else 1) + (one < 0)[..., None] * np.array([0.35, 0.38, 0.45]) for one in (a, np.full((128, 3), -1.0), b)], 1)[:, :], 720)
    usual = flow()
    pair('flow-step', flow(pace=0.4), flow(pace=1.6), 1.1); pair('flow-viscosity', usual, flow(viscosity=1.6)); pair('flow-jacobi', flow(jacobi=2), usual)
    pair('flow-walls', flow(steps=230, walls=False), flow(steps=230)); pair('flow-solid', usual, flow(solid=lambda x, y: np.hypot(x - 0.47, y - 0.5) < 0.12)); pair('flow-carried', flow(keep=0.97), flow(keep=0.9995))
    pair('flow-buoyancy', flow(rise=0.7), flow(rise=6.0))
    pair('feed-center', flow(centre=(0.25, 0.12)), flow(centre=(0.7, 0.4))); pair('feed-radius', flow(radius=0.03), flow(radius=0.13), 1.4); pair('feed-rate', flow(rate=0.3), flow(rate=2.2), 1.3); pair('feed-falloff', flow(steps=12, radius=0.16, centre=(0.5, 0.5)), flow(steps=12, radius=0.16, centre=(0.5, 0.5), hard=True), 0.6)
    # The same box looked through, with one setting of the march less and more.
    box = hands / np.percentile(hands, 99.9)
    def march(absorption=9.0, emission=3.4, cool=(0.85, 0.10, 0.01), hot=(1.0, 0.55, 0.12), threshold=0.05, scale=1.0, step=1, most=10 ** 6):
        seen, left = np.zeros((*box.shape[1:], 3)), np.ones(box.shape[1:])
        for at, k in enumerate(range(box.shape[0] - 1, -1, -step)):
            if at >= most:
                break
            d = np.where(box[k] > threshold, box[k], 0) * scale
            a = 1 - np.exp(-absorption * d * step / box.shape[0] * 2)
            seen += (left * a)[..., None] * (np.array(cool) + (np.array(hot) - np.array(cool)) * np.clip(d, 0, 1)[..., None]) * emission * np.clip(d, 0, 1)[..., None] ** 0.5
            left *= 1 - a
        return (np.array([0.03, 0.03, 0.06]) + seen)[::-1]
    def two(name, a, b):
        h, w = a.shape[:2]
        save(name, np.concatenate([a[:, w // 8:-w // 8 or None], np.full((h, 3, 3), 0.35), b[:, w // 8:-w // 8 or None]], 1), 720)
    two('march-absorption', march(absorption=2.5), march(absorption=40)); two('march-emission', march(emission=1.0), march(emission=6.0)); two('march-colours', march(), march(cool=(0.05, 0.15, 0.75), hot=(0.5, 1.0, 0.9)))
    two('march-threshold', march(threshold=0.0, absorption=22), march(threshold=0.35, absorption=22)); two('march-scale', march(scale=0.35), march(scale=2.5)); two('march-step', march(step=1), march(step=20)); two('march-steps', march(most=68), march())


def show():
    print('\n'.join(films()))


{'write': write, 'draw': draw, 'figures': figures, 'list': show}[sys.argv[1]](*sys.argv[2:])
