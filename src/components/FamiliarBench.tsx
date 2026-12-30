import { useCallback, useEffect, useMemo, useRef, useState } from 'react';
import { assemble, piece, pieces, recording, routes, stations, type Choice, type Station } from '../data/familiarBench';

interface Props {
  /** Highlighted code for every part, keyed by its source. */
  lit: Record<string, string>;
  /** Where each film is served from, keyed by the choice it shows. */
  films: Record<string, string>;
}

const order: Station[] = ['start', 'look', 'time', 'hand'];
const fromHash = (hash: string): Choice | undefined => {
  const ids = hash.match(/^#make\/([a-z/]+)$/)?.[1].split('/');
  if (!ids || ids.length !== 4 || !order.every((station, i) => pieces[station].some(({ id }) => id === ids[i]))) return undefined;
  return { start: ids[0], look: ids[1], time: ids[2], hand: ids[3] };
};

/**
 * Plays by itself, unless the reader has asked for less motion. A browser whose hardware decoder
 * fails turns to software after a few errors, so an error is tried again before giving up.
 */
function Film({ film, poster, label }: { film: string; poster: string; label: string }) {
  const player = useRef<HTMLVideoElement>(null);
  useEffect(() => {
    const video = player.current;
    if (!video) return;
    video.muted = true;
    const start = () => video.play().catch(() => { if (!video.error) video.controls = true; });
    let tries = 0;
    let wanted = false;
    const again = () => {
      if (++tries > 5) return;
      video.load();
      if (wanted) start();
    };
    video.addEventListener('error', again);
    if (window.matchMedia('(prefers-reduced-motion: reduce)').matches) {
      video.controls = true;
      return () => video.removeEventListener('error', again);
    }
    const watch = new IntersectionObserver(([entry]) => {
      wanted = entry.isIntersecting;
      if (wanted) start();
      else video.pause();
    });
    watch.observe(video);
    return () => {
      watch.disconnect();
      video.removeEventListener('error', again);
    };
  }, []);
  return <video ref={player} src={film} poster={poster} aria-label={label} width={720} height={720} muted loop playsInline preload="metadata" />;
}

export default function FamiliarBench({ lit, films }: Props) {
  const [routeId, setRouteId] = useState<string | null>(routes[0].id);
  const [step, setStep] = useState(0);
  const [choice, setChoice] = useState<Choice>(routes[0].steps[0].choice);
  const [changed, setChanged] = useState<Station[]>([]);
  const [copied, setCopied] = useState(false);
  const bench = useRef<HTMLDivElement>(null);
  const code = useRef<HTMLDivElement>(null);
  const live = useRef(choice);
  live.current = choice;

  const parts = useMemo(() => assemble(choice), [choice]);
  const start = piece('start', choice.start);
  const route = routes.find(({ id }) => id === routeId);

  const take = useCallback((next: Choice) => {
    setChanged(order.filter((station) => next[station] !== live.current[station]));
    setChoice(next);
  }, []);

  const walk = (id: string, to: number) => {
    const next = routes.find((item) => item.id === id)!;
    setRouteId(id);
    setStep(to);
    take(next.steps[to].choice);
  };

  const pick = (station: Station, id: string) => {
    setRouteId(null);
    take({ ...choice, [station]: id });
  };

  useEffect(() => {
    const read = () => {
      const next = fromHash(window.location.hash);
      if (!next) return;
      setRouteId(null);
      take(next);
      bench.current?.scrollIntoView({ block: 'start' });
    };
    read();
    window.addEventListener('hashchange', read);
    return () => window.removeEventListener('hashchange', read);
  }, [take]);

  // Bring what was just added into view, inside the program only.
  useEffect(() => {
    const box = code.current;
    const fresh = [...box?.querySelectorAll<HTMLElement>('[data-fresh]') ?? []].at(-1);
    if (!box) return;
    const top = fresh ? fresh.offsetTop - Math.max(0, (box.clientHeight - fresh.offsetHeight) / 2) : 0;
    box.scrollTo({ top, behavior: window.matchMedia('(prefers-reduced-motion: reduce)').matches ? 'auto' : 'smooth' });
  }, [parts]);

  const copy = async () => {
    await navigator.clipboard.writeText(parts.map(({ code }) => code).join('\n'));
    setCopied(true);
    window.setTimeout(() => setCopied(false), 1600);
  };

  const point = choice.start === 'point';
  const round = choice.time === 'turn' && (choice.start === 'circle' || (choice.start === 'pot' && choice.look === 'lit'));
  const sees = [start.sees, start.solid ? piece('look', choice.look).sees : '',
    choice.time === 'still' || point || round ? '' : piece('time', choice.time).sees,
    round ? 'It turns, and nothing shows it, because it is the same from every side.' : '',
    choice.hand === 'none' ? '' : point && choice.hand === 'fader' ? 'A fader along the bottom.' : piece('hand', choice.hand).sees,
    point && (choice.time !== 'still' || choice.hand === 'fader') ? 'A point has no width or side, so only a move can show on it. Try a square.' : '',
  ].filter(Boolean).join(' ');

  const shot = recording(choice);

  return (
    <div className="bench" id="bench" ref={bench}>
      <div className="bench__routes" data-markdown-exclude="true" role="group" aria-label="Follow one thing">
        <span className="bench__hint">Follow one thing</span>
        {routes.map(({ id, title }) => (
          <button key={id} type="button" aria-pressed={id === routeId} onClick={() => walk(id, 0)}>{title}</button>
        ))}
      </div>

      <div className="bench__walk" aria-live="polite">
        {route ? (
          <>
            <ol data-markdown-exclude="true">
              {route.steps.map(({ say }, i) => (
                <li key={say}><button type="button" aria-current={i === step ? 'step' : undefined}
                  aria-label={`Step ${i + 1} of ${route.steps.length}`} onClick={() => walk(route.id, i)}>{i + 1}</button></li>
              ))}
            </ol>
            <p>{route.steps[step].say}</p>
            <button type="button" className="bench__next" disabled={step === route.steps.length - 1}
              onClick={() => walk(route.id, step + 1)}>Next</button>
          </>
        ) : <p>Yours now. Swap any piece, or go back to a path above.</p>}
      </div>

      <div className="bench__stations" data-markdown-exclude="true">
        {stations.map(({ id, title, asks, accent }) => {
          const idle = id === 'look' && !start.solid;
          return (
            <fieldset key={id} data-study-accent={accent} disabled={idle} data-changed={changed.includes(id) || undefined}>
              <legend>{title}<small>{idle ? 'for solids' : asks}</small></legend>
              <div>
                {pieces[id].map((item) => (
                  <label key={item.id}>
                    <input type="radio" name={`bench-${id}`} value={item.id} checked={choice[id] === item.id}
                      onChange={() => pick(id, item.id)} />
                    <span>{item.title}</span>
                  </label>
                ))}
              </div>
            </fieldset>
          );
        })}
      </div>

      <div className="bench__work">
        <div className="bench__code" ref={code} tabIndex={0} role="region" aria-label="The program">
          <button type="button" className="bench__copy" onClick={copy}>{copied ? 'Copied' : 'Copy it all'}</button>
          {parts.map(({ from, code }, i) => {
            const accent = stations.find(({ id }) => id === from)?.accent;
            return <div key={`${from}-${i}-${code}`} className="bench__part" data-study-accent={accent}
              data-fresh={(changed as string[]).includes(from) || undefined}
              dangerouslySetInnerHTML={{ __html: lit[code] ?? '' }} />;
          })}
        </div>
        <figure className="bench__sketch">
          {shot.film
            ? <Film key={shot.film} film={films[shot.id]} poster={shot.poster} label={sees} />
            : <img src={shot.poster} alt={sees} width={720} height={720} />}
          <figcaption>
            <strong>You should see</strong> {sees}
            <small>Recorded from this program, running in MayaFlux.</small>
          </figcaption>
          <p className="bench__run">MayaFlux runs on your own machine, not in the browser. Paste the program into <code>compose()</code> in
            your project and it is yours to change. <a href="/download/">Get MayaFlux</a></p>
          <p className="bench__more">
            {order.map((station) => piece(station, choice[station])).filter(({ more, id }) => more && !(id === choice.look && !start.solid))
              .map(({ id, title, more }) => <a key={id} href={`#${more}`}>More on: {title.toLowerCase()}</a>)}
          </p>
        </figure>
      </div>
    </div>
  );
}
