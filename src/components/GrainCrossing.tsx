import { useEffect, useRef, useState } from 'react';
import { grainColour, partAt, partColours } from '../data/grainColour';
import { useBench } from './useBench';

/** Seconds into the recording, its length, seconds into the result, its weight, and its level left and right. */
type Grain = [from: number, long: number, to: number, weight: number, left: number, right: number];
interface Lane { grains: Grain[]; left: number[]; right?: number[] }
interface Source { seconds: number; peaks: number[] }
interface Take { source: string; seconds: number; laid: number; heads: [lane: number, speed: number, side: number][]; lanes: Lane[] }
interface Data { sources: Record<string, Source>; takes: Record<string, Take> }

export interface Version { take: string; src: string; from?: string; to?: string }
export interface Shown { id: string; title: string; versions: Version[] }
interface Props { source: string; parts: string[]; programs: Shown[] }

const PER_SECOND = 40;
const SOURCE = 92, CROSSING = 150, RESULT = 104, NEXT = 74;

/** The words of the chain, and the explanation each one has in the lesson. */
const TERMS: Record<string, number> = {
  Grains: 1, windows: 2, cut: 2, select: 3, order: 4, joined: 5, scatter: 5, contour: 6, to_container: 7, to_stream: 7,
};

const around = (at: number, whole: number) => ((at % whole) + whole) % whole;

export default function GrainCrossing({ source, parts, programs }: Props) {
  const { root, before, after, on, version, choose, playing, now, setNow, toggle, heard, step, tab } = useBench(programs, TERMS);
  const canvas = useRef<HTMLCanvasElement>(null);
  const settled = useRef(false);
  const [data, setData] = useState<Data>();
  const { title, versions } = programs[on];
  const take = data?.takes[versions[version].take];
  const whole = take && data?.sources[take.source];
  const lanes = take?.lanes.length ?? 1;
  const height = SOURCE + CROSSING + RESULT + (lanes - 1) * NEXT;

  useEffect(() => { import('../data/foundationsCut.json').then(({ default: read }) => setData(read as unknown as Data)); }, []);

  useEffect(() => {
    const face = canvas.current;
    if (!face || !whole || !take) return;
    const context = face.getContext('2d')!;
    const heard = document.createElement('canvas'), faint = document.createElement('canvas');
    let wide = 0, scale = 1, frame = 0, come = settled.current && !matchMedia('(prefers-reduced-motion: reduce)').matches ? performance.now() : 0, passed: Set<Grain>[] = [], last = 0;
    const span = Math.max(whole.seconds, take.laid);
    const loudest = (...strips: (number[] | undefined)[]) => Math.max(1, ...strips.flatMap((strip) => strip ?? []));
    // A strip is drawn as tall as it can be, so its height says nothing about the strips beside it.
    const most = [loudest(whole.peaks), ...take.lanes.map(({ left, right }) => loudest(left, right))];
    const x = (seconds: number) => seconds / span * wide;
    const top = (lane: number) => SOURCE + CROSSING + lane * NEXT + (lane ? RESULT - NEXT : 0);
    const tall = (lane: number) => lane ? NEXT - 10 : take.lanes.length > 1 ? NEXT - 10 : RESULT;

    /** The stretch of a strip a grain covers, each bar as high as the sound there and in the colour of where in the recording it is from. */
    const bars = (to: CanvasRenderingContext2D, left: number[], right: number[] | undefined, at: number, from: number, long: number, y: number, h: number, loud: number) => {
      const step = wide / span / PER_SECOND;
      const first = Math.round(at * PER_SECOND), end = Math.max(first + 1, Math.round((at + long) * PER_SECOND));
      for (let n = first; n < end && n < left.length; n++) {
        const up = Math.max(0.5, left[n] / loud * h / 2), down = Math.max(0.5, (right ?? left)[n] / loud * h / 2);
        to.fillStyle = grainColour((from + (n + 0.5) / PER_SECOND - at) / whole.seconds);
        to.fillRect(n * step, y + h / 2 - up, Math.max(0.7, step - 0.5), up + down);
      }
    };
    const cross = (to: CanvasRenderingContext2D, lane: number, [from, long, laid]: Grain, alpha: number, width: number) => {
      const a = x(from + long / 2), b = x(laid + long / 2), y = SOURCE + 3, end = top(lane) - 3;
      to.globalAlpha = alpha;
      to.lineWidth = width;
      to.beginPath();
      to.moveTo(a, y);
      to.bezierCurveTo(a, y + (end - y) * 0.55, b, end - (end - y) * 0.55, b, end);
      to.stroke();
    };
    const draw = (to: CanvasRenderingContext2D, lane: number, grain: Grain, strips: number, thread: number, width: number) => {
      const [from, long, laid] = grain;
      to.strokeStyle = grainColour((from + long / 2) / whole.seconds);
      cross(to, lane, grain, thread, width);
      to.globalAlpha = strips;
      bars(to, whole.peaks, undefined, from, from, long, 0, SOURCE, most[0]);
      bars(to, take.lanes[lane].left, take.lanes[lane].right, laid, from, long, top(lane), tall(lane), most[lane + 1]);
    };
    const fit = (sheet: HTMLCanvasElement) => {
      sheet.width = wide * scale;
      sheet.height = height * scale;
      const to = sheet.getContext('2d')!;
      to.setTransform(scale, 0, 0, scale, 0, 0);
      return to;
    };
    const many = (lane: number) => Math.min(0.5, 70 / take.lanes[lane].grains.length);

    const place = ([lane, speed]: Take['heads'][number], at: number) => take.heads.length > 1 || lane
      ? around(at * speed, take.lanes[lane].grains.reduce((most, [, long, to]) => Math.max(most, to + long), 0)) : at;

    const show = () => {
      frame = 0;
      const first = before.current!, second = after.current!;
      const player = !first.paused ? first : !second.paused ? second : second.currentTime ? second : first.currentTime ? first : undefined;
      const at = player?.currentTime ?? 0;
      const to = heard.getContext('2d')!;
      if (Math.abs(at - last) > 0.5 || at < last) { to.clearRect(0, 0, wide, height); passed = take.lanes.map(() => new Set()); }
      context.clearRect(0, 0, wide, height);
      // The recording stays where it is from tab to tab, and what is made of it comes in under it.
      const here = come ? Math.min(1, (performance.now() - come) / 450) : 1;
      if (here === 1) come = 0;
      context.globalAlpha = player ? 0.28 : 1;
      context.drawImage(faint, 0, 0, wide * scale, SOURCE * scale, 0, 0, wide, SOURCE);
      context.globalAlpha *= here;
      context.drawImage(faint, 0, SOURCE * scale, wide * scale, (height - SOURCE) * scale, 0, SOURCE, wide, height - SOURCE);
      context.globalAlpha = 1;
      if (player) {
        const heads = player === first ? take.lanes.map((_, lane) => ({ lane, on: at, of: 0 })) : take.heads.map((head) => ({ lane: head[0], on: place(head, at), of: 2 }));
        const lit: [number, Grain][] = [];
        let heardNow = 0;
        for (const { lane, on, of } of heads) {
          for (const grain of take.lanes[lane].grains) {
            if (grain[of] > on || grain[of] + grain[1] <= on) {
              // What went by between two pictures is filled in, so a slow screen leaves no holes.
              if (!(grain[of] <= on && grain[of] > last && take.heads.length === 1)) continue;
            } else {
              lit.push([lane, grain]);
              heardNow |= 1 << partAt((grain[0] + on - grain[of]) / whole.seconds);
            }
            if (passed[lane].has(grain)) continue;
            passed[lane].add(grain);
            draw(to, lane, grain, 0.95, many(lane), 1);
          }
        }
        context.drawImage(heard, 0, 0, wide, height);
        for (const [lane, grain] of lit) draw(context, lane, grain, 1, 1, 2.5);
        context.globalAlpha = 1;
        context.fillStyle = '#fff';
        for (const { lane, on, of } of heads) context.fillRect(x(on) - 0.75, of ? top(lane) - 2 : 0, 1.5, of ? tall(lane) + 4 : SOURCE);
        setNow(heardNow);
      }
      last = at;
      if (come || (player && !player.paused)) frame = requestAnimationFrame(show);
    };
    const soon = () => { frame ||= requestAnimationFrame(show); };

    const lay = () => {
      wide = face.clientWidth;
      if (!wide) return;
      scale = Math.min(2, window.devicePixelRatio || 1);
      fit(face);
      fit(heard);
      const to = fit(faint);
      passed = take.lanes.map(() => new Set());
      last = Infinity;
      take.lanes.forEach(({ grains }, lane) => grains.forEach((grain) => draw(to, lane, grain, 0.9, many(lane), 1)));
      soon();
    };
    const size = new ResizeObserver(lay);
    size.observe(face);
    settled.current = true;

    const seek = (event: PointerEvent) => {
      const { left, top: upper } = face.getBoundingClientRect();
      const y = event.clientY - upper, seconds = (event.clientX - left) / wide * span;
      const player = y < SOURCE + CROSSING / 2 ? before.current! : after.current!;
      const end = player === before.current ? whole.seconds : Math.min(take.seconds, take.laid);
      if (seconds >= end) return;
      const go = () => { player.currentTime = seconds; };
      if (player.readyState) go();
      else player.addEventListener('loadedmetadata', go, { once: true });
      player.play();
    };
    face.addEventListener('pointerdown', seek);
    const players = [before.current!, after.current!];
    for (const player of players) for (const what of ['play', 'pause', 'seeked', 'ended']) player.addEventListener(what, soon);
    return () => {
      size.disconnect();
      cancelAnimationFrame(frame);
      face.removeEventListener('pointerdown', seek);
      for (const player of players) for (const what of ['play', 'pause', 'seeked', 'ended']) player.removeEventListener(what, soon);
    };
  }, [whole, take, height]);

  return (
    <div className="crossing" ref={root} data-playing={playing}>
      <div className="crossing__tabs" role="tablist" aria-label="What is made of the recording" onKeyDown={step}>
        {programs.map(({ id, title: name }, n) => <button key={id} {...tab(n)}>{name}</button>)}
      </div>
      <div className="crossing__row">
        <button type="button" className="crossing__play" aria-pressed={playing === 'before'} onClick={() => toggle('before')}>The recording</button>
      </div>
      <ol className="crossing__parts" aria-label="What the recording is put together from">
        {parts.map((name, n) => <li key={name} style={{ color: partColours[n] }} data-heard={(playing && now >> n & 1) || undefined}>{name}</li>)}
      </ol>
      <canvas ref={canvas} style={{ height }} aria-hidden="true" />
      <div className="crossing__row">
        <button type="button" className="crossing__play" aria-pressed={playing === 'after'} onClick={() => toggle('after')}>{title}</button>
        {versions.length > 1 && (
          <div className="crossing__versions" role="group" aria-label="The program as printed, or with one thing changed">
            {versions.map(({ take: name, to }, n) => (
              <button type="button" key={name} aria-pressed={n === version} onClick={() => choose(n)}><code>{to ?? 'as printed'}</code></button>
            ))}
          </div>
        )}
      </div>
      <audio ref={before} src={source} preload="none" aria-label="The recording" {...heard('before')} />
      <audio ref={after} src={versions[version].src} preload="none" aria-label={title} {...heard('after')} />
    </div>
  );
}
