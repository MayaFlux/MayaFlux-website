import { useEffect, useRef, useState } from 'react';
import type React from 'react';
import { spread } from '../data/grainColour';
import { useBench } from './useBench';

/**
 * What was so while the program was filmed: how loud each ear is, how far the picture is from itself, when it was clicked, how present each layer is
 * from 0 to 9, numbers the program gave its shader, and when a layer was thrown, which and how many seconds back. All evenly spaced over the film.
 */
interface Strip {
  seconds: number;
  left?: number[];
  right?: number[];
  moved?: number[];
  clicks?: number[];
  rows?: string[];
  lines?: [name: string, values: number[]][];
  cuts?: [at: number, layer: number, back: number][];
}

export interface Shown {
  id: string;
  title: string;
  picture: string;
  pictured: string;
  ratio: number;
  /** What is seen, what is said about each version, and what can be changed besides, as the HTML of the lesson. */
  intro?: string;
  more: string[];
  versions: { take: string; src: string; still: string; from?: string; to?: string; says?: string }[];
}
interface Props { programs: Shown[]; about: 'shaders' | 'stacks' | 'shapes' | 'volumes' }

const LEFT = '#7b86ff', RIGHT = '#f7bd4f', BOTH = '#e87be0', MOVED = '#4fd0b0';
const SOUND = 76, GAP = 12, PICTURE = 46, CUTS = 5 * 15;
const LINES = ['#4fd0b0', '#f7bd4f', '#7b86ff'];
const rowHeight = (rows: string[]) => rows.length > 12 ? 4 : 11;

/** The bands under a film, from the top, as far as it has them. */
function bands({ left, moved, rows, lines, cuts }: Strip) {
  const all: [band: 'sound' | 'moved' | 'rows' | 'lines' | 'cuts', height: number][] = [];
  if (left) all.push(['sound', SOUND]);
  if (moved) all.push(['moved', PICTURE]);
  if (rows) all.push(['rows', rows.length * rowHeight(rows)]);
  if (lines) all.push(['lines', left ? PICTURE : SOUND]);
  if (cuts) all.push(['cuts', CUTS]);
  let top = 0;
  const placed = all.map(([band, height]) => { const at = top; top += height + GAP; return { band, height, at }; });
  return { placed, height: top - GAP };
}

/** The words of the programs, and the explanation each one has in the lesson. */
const TERMS: Record<string, number> = {
  texture: 1, setup_rendering: 2, bind_audio_buffer: 3, get_buffer: 4, get_audio_buffer: 4, feed: 5,
};
const STACK_TERMS: Record<string, number> = {
  create_chimera: 1, settings: 1, from: 2, record: 3, lag: 4, speed: 4, cut: 4, layer_data: 5, params: 5, every: 6, level: 6, on_impulse: 7, get_buffer: 7, sort_values: 8,
};
const SHAPE_TERMS: Record<string, number> = {
  mint: 2, generate_parametric_surface: 3, generate_explicit_surface: 3, generate_tube: 3, generate_revolution: 3, set_mesh: 4, bind_orbit_preset: 5, settings: 6, Phasor: 7, Polynomial: 7, on_impulse: 7,
  measure: 8, rms: 8, kurtosis: 8, estimate_frequency: 8, low_frequency_energy: 8, create_sampler: 8, get_slot: 9, save_mesh_snapshot: 12,
};
const VOLUME_TERMS: Record<string, number> = {
  settings: 6, declare_scalar: 2, seed: 2, read_volume: 3, get_bounds: 3, evolve: 4, influx: 5, configure: 6, then: 7, add_slots: 8, map: 8, normalize_coords: 9,
};
const ABOUT = {
  shaders: { terms: TERMS, tabs: 'What a sound does to a picture' },
  stacks: { terms: STACK_TERMS, tabs: 'What a stack of pictures can become' },
  shapes: { terms: SHAPE_TERMS, tabs: 'What a sound does to a shape' },
  volumes: { terms: VOLUME_TERMS, tabs: 'What a simulation can be fed with' },
};

/** What is different in a version, without the words around it that are the same. */
const short = (to: string) => to.length > 30 ? `${to.slice(0, 28)}…` : to;

/** A film of each program beside the pictures it began with, over the sound or the numbers that moved it, in the film's own time. */
export default function FilmStrip({ programs, about }: Props) {
  const { root, after, on, version, choose, playing, toggle, heard, step, tab } = useBench(programs, ABOUT[about].terms);
  const film = after as unknown as React.RefObject<HTMLVideoElement>;
  const canvas = useRef<HTMLCanvasElement>(null);
  const [data, setData] = useState<Record<string, Strip>>();
  const { title, picture, pictured, ratio, intro, more, versions } = programs[on];
  const { take, src, still } = versions[version];
  const strip = data?.[take];
  const tall = strip ? bands(strip).height : SOUND + GAP + PICTURE;

  useEffect(() => { import('../data/foundationsFilms.json').then(({ default: read }) => setData(read as unknown as Record<string, Strip>)); }, []);

  useEffect(() => {
    const face = canvas.current, player = film.current;
    if (!face || !player || !strip) return;
    const context = face.getContext('2d')!;
    let wide = 0, frame = 0;
    const { placed, height } = bands(strip);
    const draw = (upTo: number, strong: number) => {
      const last = upTo / strip.seconds;
      context.globalAlpha = strong;
      for (const { band, height: high, at: top } of placed) {
        if (band === 'sound') {
          const { left, right } = strip, half = high / 2, bar = wide / left!.length;
          for (let n = 0; n < left!.length * last; n++) {
            const up = Math.max(0.5, left![n] / 99 * half), down = Math.max(0.5, (right ?? left)![n] / 99 * half);
            context.fillStyle = right ? LEFT : BOTH;
            context.fillRect(n * bar, top + half - up, Math.max(0.8, bar - 0.6), up);
            context.fillStyle = right ? RIGHT : BOTH;
            context.fillRect(n * bar, top + half, Math.max(0.8, bar - 0.6), down);
          }
        } else if (band === 'moved') {
          const moved = strip.moved!, step = wide / moved.length, foot = top + high;
          context.fillStyle = MOVED;
          context.beginPath();
          context.moveTo(0, foot);
          let n = 0;
          for (; n < moved.length * last; n++) context.lineTo((n + 0.5) * step, foot - moved[n] / 99 * (high - 2));
          context.lineTo(n * step, foot);
          context.fill();
        } else if (band === 'rows') {
          const rows = strip.rows!, each = rowHeight(rows);
          rows.forEach((row, layer) => {
            const step = wide / row.length, foot = top + (layer + 1) * each - 1;
            context.fillStyle = spread(layer, rows.length);
            for (let n = 0; n < row.length * last; n++) {
              const much = Number(row[n]) / 9 * (each - 1);
              if (much) context.fillRect(n * step, foot - much, step + 0.3, much);
            }
          });
        } else if (band === 'lines') {
          strip.lines!.forEach(([, values], which) => {
            const step = wide / values.length;
            context.strokeStyle = LINES[which];
            context.lineWidth = 2;
            context.lineJoin = 'round';
            context.beginPath();
            for (let n = 0; n < values.length * last; n++) context.lineTo((n + 0.5) * step, top + high - 2 - values[n] / 99 * (high - 4));
            context.stroke();
          });
        } else {
          context.font = '11px system-ui, sans-serif';
          for (const [when, layer, back] of strip.cuts!) {
            if (when > upTo) break;
            const x = when / strip.seconds * wide, y = top + (layer - 0.5) * (high / 5);
            context.fillStyle = spread(layer - 1, 5);
            context.fillRect(x, y - 5, 3, 10);
            if (strip.cuts!.length < 14) context.fillText(`${back.toFixed(1)} s back`, x + 8, y + 4);
          }
        }
      }
      context.globalAlpha = 1;
    };
    const show = () => {
      frame = 0;
      const at = player.currentTime, begun = at > 0 || !player.paused;
      context.clearRect(0, 0, wide, height);
      draw(strip.seconds, begun ? 0.3 : 1);
      context.fillStyle = '#eceae6';
      for (const click of strip.clicks ?? []) {
        const x = click / strip.seconds * wide;
        context.fillRect(x, 0, 1, height);
        context.font = '12px system-ui, sans-serif';
        context.fillText('click', x + 5, 11);
      }
      if (begun) {
        draw(at, 1);
        context.fillStyle = '#fff';
        context.fillRect(at / strip.seconds * wide - 0.75, 0, 1.5, height);
      }
      if (!player.paused) frame = requestAnimationFrame(show);
    };
    const soon = () => { frame ||= requestAnimationFrame(show); };
    const size = new ResizeObserver(() => {
      wide = face.clientWidth;
      const scale = Math.min(2, window.devicePixelRatio || 1);
      face.width = wide * scale;
      face.height = height * scale;
      context.setTransform(scale, 0, 0, scale, 0, 0);
      soon();
    });
    size.observe(face);
    const seek = (event: PointerEvent) => {
      const box = face.getBoundingClientRect(), to = (event.clientX - box.left) / box.width * strip.seconds;
      const go = () => { player.currentTime = to; };
      if (player.readyState) go();
      else player.addEventListener('loadedmetadata', go, { once: true });
      player.play();
    };
    face.addEventListener('pointerdown', seek);
    const events = ['play', 'pause', 'seeked', 'ended', 'emptied'];
    for (const what of events) player.addEventListener(what, soon);
    return () => {
      size.disconnect();
      cancelAnimationFrame(frame);
      face.removeEventListener('pointerdown', seek);
      for (const what of events) player.removeEventListener(what, soon);
    };
  }, [strip]);

  return (
    <div className="crossing films" ref={root} data-playing={playing}>
      <div className="crossing__tabs" role="tablist" aria-label={ABOUT[about].tabs} onKeyDown={step}>
        {programs.map(({ id, title: name }, n) => <button key={id} {...tab(n)}>{name}</button>)}
      </div>
      <div className="films__stage" data-square={ratio < 1.2 || undefined}>
        <video ref={film} src={src} poster={still} style={{ aspectRatio: ratio }} preload="none" playsInline aria-label={`${title}, filmed`}
          onClick={() => toggle('after')} {...(heard('after') as object)} />
        <div className="films__beside">
          <figure>
            <img src={picture} alt="What the program begins with" loading="lazy" />
            <figcaption>{pictured}</figcaption>
          </figure>
          {intro && <div className="films__intro" dangerouslySetInnerHTML={{ __html: intro }} />}
        </div>
      </div>
      <div className="crossing__row">
        <button type="button" className="crossing__play" aria-pressed={playing === 'after'} onClick={() => toggle('after')}>{title}</button>
        <p className="films__key">
          {strip?.left && (strip.right ? <><span style={{ color: LEFT }}>left ear</span> <span style={{ color: RIGHT }}>right ear</span></> : <span style={{ color: BOTH }}>the sound</span>)}
          {strip?.moved && <span style={{ color: MOVED }}>how far the picture moves</span>}
          {strip?.rows && <span>how present each picture is, a row for each</span>}
          {strip?.lines?.map(([name], n) => <span key={name} style={{ color: LINES[n] }}>{name}</span>)}
          {strip?.cuts && <span>when a layer is thrown, a row for each layer</span>}
        </p>
      </div>
      <canvas ref={canvas} style={{ height: tall }} aria-hidden="true" />
      {versions.length > 1 && (
        <div className="films__changes">
          <p>Change one thing</p>
          <ul>
            {versions.map(({ take: name, to, still: shown, says }, n) => (
              <li key={name}>
                <button type="button" aria-pressed={n === version} onClick={() => choose(n)}>
                  <img src={shown} alt="" style={{ aspectRatio: ratio }} loading="lazy" />
                  {says ? <span dangerouslySetInnerHTML={{ __html: says }} /> : <span>{n ? <code>{short(to!)}</code> : <strong>As printed</strong>}</span>}
                </button>
              </li>
            ))}
            {more.map((said) => <li key={said} dangerouslySetInnerHTML={{ __html: said }} />)}
          </ul>
        </div>
      )}
    </div>
  );
}
