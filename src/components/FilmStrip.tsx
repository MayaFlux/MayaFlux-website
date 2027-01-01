import { useEffect, useRef, useState } from 'react';
import type React from 'react';
import { useBench } from './useBench';

/** How loud each ear is, forty times a second, how far the picture is from itself, thirty times a second, and when it was clicked. */
interface Strip { seconds: number; left: number[]; right?: number[]; moved: number[]; clicks?: number[] }

export interface Shown {
  id: string;
  title: string;
  picture: string;
  versions: { take: string; src: string; still: string; from?: string; to?: string }[];
}
interface Props { programs: Shown[] }

const LEFT = '#7b86ff', RIGHT = '#f7bd4f', BOTH = '#e87be0', MOVED = '#4fd0b0';
const SOUND = 76, GAP = 12, PICTURE = 46, HEIGHT = SOUND + GAP + PICTURE;

/** The words of the programs, and the explanation each one has in the lesson. */
const TERMS: Record<string, number> = {
  texture: 1, setup_rendering: 2, bind_audio_buffer: 3, get_buffer: 4, get_audio_buffer: 4, feed: 5,
};

/** A film of each program beside the picture it began with, over the sound and how far the picture moved, both in the film's own time. */
export default function FilmStrip({ programs }: Props) {
  const { root, after, on, version, choose, playing, toggle, heard, step, tab } = useBench(programs, TERMS);
  const film = after as unknown as React.RefObject<HTMLVideoElement>;
  const canvas = useRef<HTMLCanvasElement>(null);
  const [data, setData] = useState<Record<string, Strip>>();
  const { title, picture, versions } = programs[on];
  const { take, src, still } = versions[version];
  const strip = data?.[take];

  useEffect(() => { import('../data/foundationsFilms.json').then(({ default: read }) => setData(read as unknown as Record<string, Strip>)); }, []);

  useEffect(() => {
    const face = canvas.current, player = film.current;
    if (!face || !player || !strip) return;
    const context = face.getContext('2d')!;
    let wide = 0, frame = 0;
    const draw = (upTo: number, strong: number) => {
      const { left, right, moved, seconds } = strip;
      const last = upTo / seconds, half = SOUND / 2;
      context.globalAlpha = strong;
      const bar = wide / left.length;
      for (let n = 0; n < left.length * last; n++) {
        const up = Math.max(0.5, left[n] / 99 * half), down = Math.max(0.5, (right ?? left)[n] / 99 * half);
        context.fillStyle = right ? LEFT : BOTH;
        context.fillRect(n * bar, half - up, Math.max(0.8, bar - 0.6), up);
        context.fillStyle = right ? RIGHT : BOTH;
        context.fillRect(n * bar, half, Math.max(0.8, bar - 0.6), down);
      }
      const wide1 = wide / moved.length;
      context.fillStyle = MOVED;
      context.beginPath();
      context.moveTo(0, HEIGHT);
      let n = 0;
      for (; n < moved.length * last; n++) context.lineTo((n + 0.5) * wide1, HEIGHT - moved[n] / 99 * (PICTURE - 2));
      context.lineTo(n * wide1, HEIGHT);
      context.fill();
      context.globalAlpha = 1;
    };
    const show = () => {
      frame = 0;
      const at = player.currentTime, begun = at > 0 || !player.paused;
      context.clearRect(0, 0, wide, HEIGHT);
      draw(strip.seconds, begun ? 0.3 : 1);
      context.fillStyle = '#eceae6';
      for (const click of strip.clicks ?? []) {
        const x = click / strip.seconds * wide;
        context.fillRect(x, 0, 1, HEIGHT);
        context.font = '12px system-ui, sans-serif';
        context.fillText('click', x + 5, 11);
      }
      if (begun) {
        draw(at, 1);
        context.fillStyle = '#fff';
        context.fillRect(at / strip.seconds * wide - 0.75, 0, 1.5, HEIGHT);
      }
      if (!player.paused) frame = requestAnimationFrame(show);
    };
    const soon = () => { frame ||= requestAnimationFrame(show); };
    const size = new ResizeObserver(() => {
      wide = face.clientWidth;
      const scale = Math.min(2, window.devicePixelRatio || 1);
      face.width = wide * scale;
      face.height = HEIGHT * scale;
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
      <div className="crossing__tabs" role="tablist" aria-label="What a sound does to a picture" onKeyDown={step}>
        {programs.map(({ id, title: name }, n) => <button key={id} {...tab(n)}>{name}</button>)}
      </div>
      <div className="films__stage">
        <video ref={film} src={src} poster={still} width={1280} height={720} preload="none" playsInline aria-label={`${title}, filmed`}
          onClick={() => toggle('after')} {...(heard('after') as object)} />
        <div className="films__beside">
          <figure>
            <img src={picture} alt="The picture before any sound has reached it" width={1280} height={720} />
            <figcaption>The picture</figcaption>
          </figure>
          {versions.length > 1 && (
            <div className="films__versions" role="group" aria-label="The program as printed, or with one thing changed">
              {versions.map(({ take: name, to, still: shown }, n) => (
                <button type="button" key={name} aria-pressed={n === version} onClick={() => choose(n)}>
                  <img src={shown} alt="" width={1280} height={720} loading="lazy" /><code>{n ? to : 'as printed'}</code>
                </button>
              ))}
            </div>
          )}
        </div>
      </div>
      <div className="crossing__row">
        <button type="button" className="crossing__play" aria-pressed={playing === 'after'} onClick={() => toggle('after')}>{title}</button>
        <p className="films__key">
          {strip?.right ? <><span style={{ color: LEFT }}>left ear</span> <span style={{ color: RIGHT }}>right ear</span></> : <span style={{ color: BOTH }}>the sound</span>}
          {' '}<span style={{ color: MOVED }}>how far the picture moves</span>
        </p>
      </div>
      <canvas ref={canvas} style={{ height: HEIGHT }} aria-hidden="true" />
    </div>
  );
}
