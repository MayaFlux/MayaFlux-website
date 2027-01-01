import { useEffect, useMemo, useRef, useState } from 'react';
import { spread } from '../data/grainColour';
import { useBench } from './useBench';

/** Where a playhead is in the recording, each time it turns. Nothing between two of them is a jump. */
type Point = [seconds: number, at: number] | null;
interface Reading { ear: 0 | 1 | 2; level: number; line: Point[] }
interface Take { seconds: number; reaches: number; readings: Reading[] }
interface Source { seconds: number; peaks: number[]; parts: [name: string, at: number][] }
interface Data { sources: Record<string, Source>; takes: Record<string, Take> }

export interface Material { id: string; name: string; src: string; parts: [name: string, at: number][] }
export interface Shown { id: string; title: string; versions: { take: string; srcs: Record<string, string>; from?: string; to?: string }[] }
interface Props { materials: Material[]; programs: Shown[] }

const HEIGHT = 470, FOOT = 26, GAP = 26;

/** The words of the programs, and the explanation each one has in the lesson. */
const TERMS: Record<string, number> = {
  create_sampler: 1, slice_from_range: 3, play_continuous: 3, with_time_map: 5, create_tap_set: 6, speed: 7, level: 8, repeat_every: 9, create_ring: 10, lag: 10, snapshot: 10,
};

/**
 * The recording stands at the left and is read downwards, as a page is. Time runs to the right, and every playhead draws a line:
 * the steeper, the faster and the higher it sounds, and where it climbs it reads backwards.
 */
export default function ReadingLines({ materials, programs }: Props) {
  const { root, before, after, on, version, choose, playing, now, setNow, toggle, heard, step, tab, resume } = useBench(programs, TERMS);
  const canvas = useRef<HTMLCanvasElement>(null);
  const [data, setData] = useState<Data>();
  const [which, setWhich] = useState(0);
  const { title, versions } = programs[on];
  const material = materials[which];
  const take = data?.takes[`${versions[version].take}-${material.id}`];
  const whole = data?.sources[material.id];
  const colours = useMemo(() => material.parts.map((_, n, { length }) => spread(n, length)), [material]);
  const tall = HEIGHT - FOOT;
  const plain = !take || !whole || take.reaches <= whole.seconds;

  useEffect(() => { import('../data/foundationsReadings.json').then(({ default: read }) => setData(read as unknown as Data)); }, []);

  // Both benches of the page read the same recording.
  useEffect(() => {
    const turn = (event: Event) => {
      resume.current = !after.current!.paused;
      setNow(0);
      setWhich((event as CustomEvent<number>).detail);
    };
    document.addEventListener('reading-material', turn);
    return () => document.removeEventListener('reading-material', turn);
  }, []);
  useEffect(() => {
    if (resume.current) after.current?.play();
    resume.current = false;
  }, [which]);

  useEffect(() => {
    const face = canvas.current;
    if (!face || !take || !whole) return;
    const context = face.getContext('2d')!, lit = document.createElement('canvas');
    let wide = 0, scale = 1, strip = 0, left = 0, frame = 0;
    const starts = material.parts.map(([, at]) => at);
    const partOf = (at: number) => Math.max(0, starts.findLastIndex((start) => start <= ((at % whole.seconds) + whole.seconds) % whole.seconds + 0.001));
    const y = (at: number) => 2 + at / take.reaches * (tall - 4);
    const x = (seconds: number) => left + seconds / take.seconds * (wide - left - 12);

    const recording = (to: CanvasRenderingContext2D) => {
      const step = take.reaches / Math.floor((tall - 4) / 2);
      for (let at = 0; at < take.reaches; at += step) {
        const from = Math.floor((at % whole.seconds) / whole.seconds * whole.peaks.length), until = Math.max(from + 1, Math.floor(((at % whole.seconds) + step) / whole.seconds * whole.peaks.length));
        const loud = Math.max(...whole.peaks.slice(from, until)) / 99;
        const w = Math.max(1, loud ** 0.7 * strip);
        to.fillStyle = colours[partOf(at)];
        to.fillRect((strip - w) / 2, y(at), w, 1.35);
      }
    };
    const lines = (to: CanvasRenderingContext2D) => {
      to.lineCap = 'round';
      to.lineJoin = 'round';
      for (const { line, level } of take.readings) {
        to.lineWidth = 1 + 2.2 * level;
        for (let n = 1; n < line.length; n++) {
          const a = line[n - 1], b = line[n];
          if (!a || !b) continue;
          // A stretch over several parts has the colour of each.
          const pieces = Math.max(1, Math.ceil(Math.abs(b[1] - a[1]) / 0.06));
          for (let piece = 0; piece < pieces; piece++) {
            const [t, u] = [piece / pieces, (piece + 1) / pieces];
            to.strokeStyle = colours[partOf(a[1] + (b[1] - a[1]) * (t + u) / 2)];
            to.beginPath();
            to.moveTo(x(a[0] + (b[0] - a[0]) * t), y(a[1] + (b[1] - a[1]) * t));
            to.lineTo(x(a[0] + (b[0] - a[0]) * u), y(a[1] + (b[1] - a[1]) * u));
            to.stroke();
          }
        }
      }
    };
    /** Where a playhead is now, or nothing when it has not entered. */
    const place = ({ line }: Reading, t: number) => {
      const n = line.findIndex((point) => point && point[0] > t), b = line[n], a = n > 0 ? line[n - 1] : undefined;
      if (!b) { const last = line.at(-1); return n < 0 && last && t - last[0] < 0.05 ? last[1] : undefined; }
      if (!a) { const last = line[n - 2]; return last && b[0] - t < 0.02 ? last[1] : undefined; }
      return a[1] + (b[1] - a[1]) * (t - a[0]) / (b[0] - a[0]);
    };

    const show = () => {
      frame = 0;
      const first = before.current!, second = after.current!;
      const player = !first.paused ? first : !second.paused ? second : second.currentTime ? second : first.currentTime ? first : undefined;
      const t = player?.currentTime ?? 0;
      context.clearRect(0, 0, wide, HEIGHT);
      context.globalAlpha = player ? 0.26 : 1;
      context.drawImage(lit, 0, 0, wide, HEIGHT);
      context.globalAlpha = 1;
      if (player) {
        const heads = player === first ? [{ at: t, ear: 2 }] : take.readings.flatMap((reading) => {
          const at = place(reading, t);
          return at === undefined ? [] : [{ at, ear: reading.ear }];
        });
        if (player === second) {
          // What has been played is lit.
          const edge = x(t);
          context.drawImage(lit, left * scale - 4, 0, (edge - left) * scale + 4, tall * scale, left - 4 / scale, 0, edge - left + 4 / scale, tall);
          context.fillStyle = '#ffffff55';
          context.fillRect(edge - 0.5, 0, 1, tall);
        }
        let bits = 0;
        for (const { at, ear } of heads) {
          const part = partOf(at), h = y(at);
          bits |= 1 << part;
          context.fillStyle = context.strokeStyle = colours[part];
          context.lineWidth = 1;
          context.globalAlpha = 0.55;
          context.beginPath();
          context.moveTo(0, h);
          context.lineTo(player === first ? strip : x(t), h);
          context.stroke();
          context.globalAlpha = 1;
          context.fillRect(0, h - 1.5, strip, 3);
          if (player === first) continue;
          context.beginPath();
          context.arc(x(t), h, 9, 0, 7);
          context.fill();
          context.fillStyle = '#0e0f12';
          context.font = '700 11px system-ui, sans-serif';
          context.textAlign = 'center';
          context.textBaseline = 'middle';
          context.fillText(ear === 2 ? 'LR' : ear ? 'R' : 'L', x(t), h + 0.5);
        }
        setNow(bits);
      }
      if (player && !player.paused) frame = requestAnimationFrame(show);
    };
    const soon = () => { frame ||= requestAnimationFrame(show); };
    const lay = () => {
      wide = face.clientWidth;
      if (!wide) return;
      scale = Math.min(2, window.devicePixelRatio || 1);
      strip = Math.min(110, wide * 0.17);
      left = strip + GAP;
      for (const sheet of [face, lit]) {
        sheet.width = wide * scale;
        sheet.height = HEIGHT * scale;
        sheet.getContext('2d')!.setTransform(scale, 0, 0, scale, 0, 0);
      }
      const to = lit.getContext('2d')!;
      recording(to);
      lines(to);
      to.fillStyle = '#8b8d95';
      to.font = '12px system-ui, sans-serif';
      const apart = take.seconds / (wide - left) * 90 > 5 ? 10 : 5;
      for (let t = 0; t < take.seconds - 1; t += apart) to.fillText(t ? `${t} s` : '0', x(t), HEIGHT - 6);
      soon();
    };
    const size = new ResizeObserver(lay);
    size.observe(face);

    const seek = (event: PointerEvent) => {
      const box = face.getBoundingClientRect(), px = event.clientX - box.left, py = event.clientY - box.top;
      const own = px < strip + GAP / 2;
      const player = own ? before.current! : after.current!;
      const seconds = own ? (py - 2) / (tall - 4) * take.reaches % whole.seconds : (px - left) / (wide - left - 12) * take.seconds;
      const go = () => { player.currentTime = Math.max(0, Math.min(seconds, player.duration - 0.05)); };
      if (player.readyState) go();
      else player.addEventListener('loadedmetadata', go, { once: true });
      player.play();
    };
    face.addEventListener('pointerdown', seek);
    const players = [before.current!, after.current!], events = ['play', 'pause', 'seeked', 'ended'];
    for (const player of players) for (const what of events) player.addEventListener(what, soon);
    return () => {
      size.disconnect();
      cancelAnimationFrame(frame);
      face.removeEventListener('pointerdown', seek);
      for (const player of players) for (const what of events) player.removeEventListener(what, soon);
    };
  }, [whole, take]);

  return (
    <div className="crossing readings" ref={root} data-playing={playing}>
      <div className="crossing__tabs" role="tablist" aria-label="What reads the recording" onKeyDown={step}>
        {programs.map(({ id, title: name }, n) => <button key={id} {...tab(n)}>{name}</button>)}
      </div>
      <div className="crossing__row">
        <button type="button" className="crossing__play" aria-pressed={playing === 'before'} onClick={() => toggle('before')}>The recording</button>
        <div className="crossing__versions" role="group" aria-label="Which recording is read">
          {materials.map(({ id, name }, n) => (
            <button type="button" key={id} aria-pressed={n === which} onClick={() => document.dispatchEvent(new CustomEvent('reading-material', { detail: n }))}>{name}</button>
          ))}
        </div>
      </div>
      <div className="readings__figure" style={{ height: HEIGHT }}>
        <ol className="readings__parts" aria-label="What is in the recording" data-plain={plain || undefined}>
          {material.parts.map(([name, at], n) => (
            <li key={`${name}${at}`} style={{ color: colours[n], ...(plain ? { top: at / 5 * (tall - 4) } : {}) }} data-heard={(playing && now >> n & 1) || undefined}>{name}</li>
          ))}
        </ol>
        <canvas ref={canvas} style={{ height: HEIGHT }} aria-hidden="true" />
      </div>
      <div className="crossing__row">
        <button type="button" className="crossing__play" aria-pressed={playing === 'after'} onClick={() => toggle('after')}>{title}</button>
        {versions.length > 1 && (
          <div className="crossing__versions" role="group" aria-label="The program as printed, or with one thing changed">
            {versions.map(({ take: name, to, from }, n) => (
              <button type="button" key={name} aria-pressed={n === version} onClick={() => choose(n)}><code>{n ? to || `no ${from}` : 'as printed'}</code></button>
            ))}
          </div>
        )}
      </div>
      <audio ref={before} src={material.src} preload="none" aria-label="The recording" {...heard('before')} />
      <audio ref={after} src={versions[version].srcs[material.id]} preload="none" aria-label={title} {...heard('after')} />
    </div>
  );
}
