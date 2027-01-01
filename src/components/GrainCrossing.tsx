import { useEffect, useRef, useState } from 'react';
import type React from 'react';

/** Seconds into the recording, its length, seconds into the result, its weight, and its level left and right. */
type Grain = [from: number, long: number, to: number, weight: number, left: number, right: number];
interface Lane { grains: Grain[]; left: number[]; right?: number[] }
interface Take { seconds: number; laid: number; heads: [lane: number, speed: number, side: number][]; lanes: Lane[] }
interface Data { seconds: number; source: number[]; takes: Record<string, Take> }

export interface Version { take: string; src: string; from?: string; to?: string }
export interface Shown { id: string; title: string; tryIt?: boolean; versions: Version[] }
interface Props { source: string; programs: Shown[] }

const PER_SECOND = 40;
const SOURCE = 92, CROSSING = 150, RESULT = 104, NEXT = 74;

/** A moment of the recording keeps its colour wherever it goes: from blue at the start to gold at the end. */
const COLOURS = Array.from({ length: 256 }, (_, n) => {
  const t = n / 255;
  return `oklch(${0.56 + 0.3 * t} ${0.17 - 0.03 * t} ${275 + 170 * t})`;
});

/** The words of the chain, and the explanation each one has in the lesson. */
const TERMS: Record<string, number> = {
  Grains: 1, windows: 2, cut: 2, select: 3, order: 4, joined: 5, scatter: 5, contour: 6, to_container: 7, to_stream: 7,
};

const clock = (seconds: number) => `${Math.floor(seconds / 60)}:${(seconds % 60).toFixed(1).padStart(4, '0')}`;
const around = (at: number, whole: number) => ((at % whole) + whole) % whole;

/** Put the text at an offset of some code in an element, whatever it was coloured with. */
function wrap(code: HTMLElement, text: string, offset: number, element: HTMLElement) {
  const range = document.createRange();
  const walk = document.createTreeWalker(code, NodeFilter.SHOW_TEXT);
  let at = 0, begun = false;
  for (let node = walk.nextNode(); node; node = walk.nextNode()) {
    const length = node.textContent!.length;
    if (!begun && offset < at + length) { range.setStart(node, offset - at); begun = true; }
    if (begun && offset + text.length <= at + length) { range.setEnd(node, offset + text.length - at); break; }
    at += length;
  }
  element.append(range.extractContents());
  range.insertNode(element);
}

/** What can be changed in a program, and the words in it that open their explanation. */
function mark(code: HTMLElement, { title, versions }: Shown, change: (version: number) => void) {
  if (code.dataset.marked) return;
  code.dataset.marked = 'true';
  versions.forEach(({ from }, n) => {
    if (!from) return;
    const offset = code.textContent!.indexOf(from);
    if (offset < 0) throw new Error(`"${from}" is not in the program of ${title}`);
    const button = document.createElement('button');
    button.type = 'button';
    button.className = 'plate__change';
    button.dataset.version = String(n);
    wrap(code, from, offset, button);
    button.addEventListener('click', () => change(n));
  });
  for (const [word, expansion] of Object.entries(TERMS)) {
    const offset = code.textContent!.search(new RegExp(`(?<=\\.|::)${word}(?=\\()`));
    if (offset < 0) continue;
    const term = document.createElement('button');
    term.type = 'button';
    term.className = 'plate__term';
    term.title = 'What this does';
    wrap(code, word, offset, term);
    // What can be changed is pressed to change it, and a button cannot hold another.
    if (term.closest('.plate__change')) term.replaceWith(...term.childNodes);
    else term.addEventListener('click', () => term.dispatchEvent(new CustomEvent('explain', { bubbles: true, detail: expansion })));
  }
}

export default function GrainCrossing({ source, programs }: Props) {
  const root = useRef<HTMLDivElement>(null);
  const canvas = useRef<HTMLCanvasElement>(null);
  const settled = useRef(false);
  const before = useRef<HTMLAudioElement>(null);
  const after = useRef<HTMLAudioElement>(null);
  const resume = useRef(false);
  const [data, setData] = useState<Data>();
  const [on, setOn] = useState(0);
  const [version, setVersion] = useState(0);
  const { title, versions } = programs[on];
  const [playing, setPlaying] = useState<'before' | 'after'>();
  const [now, setNow] = useState('');
  const take = data?.takes[versions[version].take];
  const lanes = take?.lanes.length ?? 1;
  const height = SOURCE + CROSSING + RESULT + (lanes - 1) * NEXT;

  useEffect(() => { import('../data/foundationsCut.json').then(({ default: read }) => setData(read as unknown as Data)); }, []);

  const panel = (n: number) => document.getElementById(`program-${programs[n].id}`);
  const open = (n: number) => {
    before.current?.pause();
    after.current?.pause();
    setVersion(0);
    setNow('');
    setOn(n);
  };

  useEffect(() => {
    programs.forEach((program, n) => {
      const code = panel(n)?.querySelector<HTMLElement>('pre code');
      if (code) mark(code, program, (changed) => {
        resume.current = !after.current!.paused;
        setVersion((was) => was === changed ? 0 : changed);
      });
    });
    // A link to a program, or to anything in its text, opens its tab.
    const follow = () => {
      const target = location.hash.length > 1 && document.getElementById(decodeURIComponent(location.hash.slice(1)));
      const n = target ? programs.findIndex((_, each) => panel(each)?.contains(target)) : -1;
      if (n >= 0) { open(n); root.current?.scrollIntoView(); }
    };
    follow();
    window.addEventListener('hashchange', follow);
    return () => window.removeEventListener('hashchange', follow);
  }, []);

  useEffect(() => { programs.forEach((_, n) => { panel(n)?.toggleAttribute('hidden', n !== on); }); }, [on]);

  useEffect(() => {
    panel(on)?.querySelectorAll<HTMLElement>('.plate__change').forEach((mark) => {
      const n = Number(mark.dataset.version), changed = n === version;
      if (changed === (mark.getAttribute('aria-pressed') === 'true') && mark.hasAttribute('aria-pressed')) return;
      mark.setAttribute('aria-pressed', String(changed));
      mark.title = changed ? `Back to ${versions[n].from}` : `Change it to ${versions[n].to}`;
      mark.textContent = changed ? versions[n].to! : versions[n].from!;
    });
    if (resume.current) after.current?.play();
    resume.current = false;
  }, [on, version]);

  // One sound at a time on the page.
  useEffect(() => {
    const quiet = ({ target }: Event) => [before, after].forEach(({ current }) => { if (current !== target) current?.pause(); });
    document.addEventListener('play', quiet, true);
    return () => document.removeEventListener('play', quiet, true);
  }, []);

  useEffect(() => {
    const face = canvas.current;
    if (!face || !data || !take) return;
    const context = face.getContext('2d')!;
    const heard = document.createElement('canvas'), faint = document.createElement('canvas');
    let wide = 0, scale = 1, frame = 0, come = settled.current && !matchMedia('(prefers-reduced-motion: reduce)').matches ? performance.now() : 0, passed: Set<Grain>[] = [], last = 0;
    const span = Math.max(data.seconds, take.laid);
    const loudest = (...strips: (number[] | undefined)[]) => Math.max(1, ...strips.flatMap((strip) => strip ?? []));
    // A strip is drawn as tall as it can be, so its height says nothing about the strips beside it.
    const most = [loudest(data.source), ...take.lanes.map(({ left, right }) => loudest(left, right))];
    const x = (seconds: number) => seconds / span * wide;
    const top = (lane: number) => SOURCE + CROSSING + lane * NEXT + (lane ? RESULT - NEXT : 0);
    const tall = (lane: number) => lane ? NEXT - 10 : take.lanes.length > 1 ? NEXT - 10 : RESULT;

    /** The stretch of a strip a grain covers, each bar as high as the sound there. */
    const bars = (to: CanvasRenderingContext2D, left: number[], right: number[] | undefined, at: number, long: number, y: number, h: number, loud: number) => {
      const step = wide / span / PER_SECOND;
      const first = Math.round(at * PER_SECOND), end = Math.max(first + 1, Math.round((at + long) * PER_SECOND));
      for (let n = first; n < end && n < left.length; n++) {
        const up = Math.max(0.5, left[n] / loud * h / 2), down = Math.max(0.5, (right ?? left)[n] / loud * h / 2);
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
      to.fillStyle = to.strokeStyle = COLOURS[Math.min(255, Math.floor((from + long / 2) / data.seconds * 256))];
      cross(to, lane, grain, thread, width);
      to.globalAlpha = strips;
      bars(to, data.source, undefined, from, long, 0, SOURCE, most[0]);
      bars(to, take.lanes[lane].left, take.lanes[lane].right, laid, long, top(lane), tall(lane), most[lane + 1]);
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
        for (const { lane, on, of } of heads) {
          for (const grain of take.lanes[lane].grains) {
            if (grain[of] > on || grain[of] + grain[1] <= on) {
              // What went by between two pictures is filled in, so a slow screen leaves no holes.
              if (!(grain[of] <= on && grain[of] > last && take.heads.length === 1)) continue;
            } else lit.push([lane, grain]);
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
        if (player === second && lit.length) {
          const places = [...new Set(lit.slice(-2).map(([, [from]]) => clock(from)))];
          setNow(take.heads.length > 1 && take.lanes.length < 2 && places.length > 1 ? `left from ${places[0]}, right from ${places[1]}` : `from ${places.at(-1)}`);
        }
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
      const end = player === before.current ? data.seconds : Math.min(take.seconds, take.laid);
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
  }, [data, take, height]);

  const toggle = (which: 'before' | 'after') => {
    const [player, other] = which === 'before' ? [before.current!, after.current!] : [after.current!, before.current!];
    if (!player.paused) return player.pause();
    other.currentTime = 0;
    player.play();
  };
  const choose = (n: number) => {
    resume.current = playing === 'after';
    setVersion(n);
  };
  const heard = (which: 'before' | 'after') => ({
    onPlay: () => setPlaying(which),
    onPause: () => setPlaying((was) => was === which ? undefined : was),
    onEnded: (event: { currentTarget: HTMLAudioElement }) => { event.currentTarget.currentTime = 0; setNow(''); },
  });

  const step = (event: React.KeyboardEvent) => {
    const to = { ArrowRight: on + 1, ArrowLeft: on - 1, Home: 0, End: programs.length - 1 }[event.key];
    if (to === undefined) return;
    event.preventDefault();
    const n = (to + programs.length) % programs.length;
    open(n);
    root.current!.querySelectorAll<HTMLElement>('[role="tab"]')[n].focus();
  };
  const tab = ({ id, title: name }: Shown, n: number) => (
    <button type="button" role="tab" key={id} aria-selected={n === on} aria-controls={`program-${id}`} tabIndex={n === on ? 0 : -1} onClick={() => open(n)}>{name}</button>
  );

  return (
    <div className="crossing" ref={root} data-playing={playing}>
      <div className="crossing__tabs" role="tablist" aria-label="What is made of the recording" onKeyDown={step}>
        <div role="presentation">{programs.map((program, n) => !program.tryIt && tab(program, n))}</div>
        <div role="presentation" data-try-it>{programs.map((program, n) => program.tryIt && tab(program, n))}</div>
      </div>
      <div className="crossing__row">
        <button type="button" className="crossing__play" aria-pressed={playing === 'before'} onClick={() => toggle('before')}>The recording</button>
      </div>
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
        <span className="crossing__now">{playing === 'after' ? now : ''}</span>
      </div>
      <audio ref={before} src={source} preload="none" aria-label="The recording" {...heard('before')} />
      <audio ref={after} src={versions[version].src} preload="none" aria-label={title} {...heard('after')} />
    </div>
  );
}
