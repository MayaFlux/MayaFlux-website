import { useEffect, useRef, useState } from 'react';
import type React from 'react';

/** A program of a bench, and the one thing that is different in each other version of it. */
export interface Program { id: string; title: string; versions: { from?: string; to?: string }[] }

const ACCENTS = ['mint', 'amber', 'lavender', 'coral', 'blue', 'rose', 'lime'];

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

/** What can be changed in a program or in its shader, and the words in them that open their explanation. */
function mark(panel: HTMLElement, { title, versions }: Program, terms: Record<string, number>, change: (versions: number[]) => void) {
  const codes = [...panel.querySelectorAll<HTMLElement>('.plate__code pre code')];
  if (!codes.length || panel.dataset.marked) return;
  panel.dataset.marked = 'true';
  versions.forEach(({ from }, n) => {
    if (!from) return;
    const code = codes.find(({ textContent }) => textContent!.includes(from));
    if (!code) throw new Error(`"${from}" is not in the program of ${title}`);
    const button = document.createElement('button');
    button.type = 'button';
    button.className = 'plate__change';
    button.dataset.version = String(n);
    // Two versions can change the same words, and then the words go from one to the next.
    const same = panel.querySelector<HTMLElement>(`.plate__change[data-from="${CSS.escape(from)}"]`);
    if (same) { same.dataset.version += ` ${n}`; return; }
    button.dataset.from = from;
    wrap(code, from, code.textContent!.indexOf(from), button);
    button.addEventListener('click', () => change(button.dataset.version!.split(' ').map(Number)));
  });
  for (const [word, expansion] of Object.entries(terms)) {
    const found = new RegExp(`(?<!\\w)${word}(?=\\()`);
    const code = codes.find(({ textContent }) => found.test(textContent!));
    if (!code) continue;
    const term = document.createElement('button');
    term.type = 'button';
    term.className = 'plate__term';
    term.title = 'What this does';
    wrap(code, word, code.textContent!.search(found), term);
    // What can be changed is pressed to change it, and a button cannot hold another.
    if (term.closest('.plate__change')) term.replaceWith(...term.childNodes);
    else term.addEventListener('click', () => term.dispatchEvent(new CustomEvent('explain', { bubbles: true, detail: expansion })));
  }
}

/**
 * What the benches of the lessons share: programs as tabs, each with its code and text in a panel of the page, versions of a program that are chosen
 * in its code or beside its name, and two players, the recording and what the program made of it. What is drawn is up to the bench.
 */
export function useBench(programs: Program[], terms: Record<string, number>) {
  const root = useRef<HTMLDivElement>(null);
  const before = useRef<HTMLAudioElement>(null);
  const after = useRef<HTMLAudioElement>(null);
  const resume = useRef(false);
  const [on, setOn] = useState(0);
  const [version, setVersion] = useState(0);
  const [playing, setPlaying] = useState<'before' | 'after'>();
  /** The parts of the recording that are heard, one bit each. */
  const [now, setNow] = useState(0);
  const { versions } = programs[on];

  const panel = (n: number) => document.getElementById(`program-${programs[n].id}`);
  const open = (n: number) => {
    before.current?.pause();
    after.current?.pause();
    setVersion(0);
    setNow(0);
    setOn(n);
  };
  const choose = (n: number) => {
    resume.current = !after.current!.paused;
    setVersion(n);
  };

  // Each program of a lesson has a colour of its own, the first that of the lesson. The logo beside the page is drawn in it while the program plays.
  useEffect(() => {
    const bench = root.current!, lesson = bench.closest<HTMLElement>('.foundation-lesson');
    if (!lesson) return;
    const tabs = [...lesson.querySelectorAll('.crossing [role="tab"]')], first = tabs.indexOf(bench.querySelector('[role="tab"]')!);
    bench.dataset.studyAccent = ACCENTS[(ACCENTS.indexOf(lesson.dataset.studyAccent!) + first + on) % ACCENTS.length];
  }, [on]);

  useEffect(() => {
    programs.forEach((program, n) => {
      const own = panel(n);
      if (own) mark(own, program, terms, (versions) => {
        resume.current = !after.current!.paused;
        // From one change of these words to the next, and back to what is printed.
        setVersion((was) => versions[versions.indexOf(was) + 1] ?? 0);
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
      const own = mark.dataset.version!.split(' ').map(Number), at = own.indexOf(version), changed = at >= 0, next = own[at + 1];
      const text = changed ? versions[version].to! : versions[own[0]].from!;
      if (mark.hasAttribute('aria-pressed') && mark.textContent === text) return;
      mark.setAttribute('aria-pressed', String(changed));
      mark.title = next ? `Change it to ${versions[next].to}` : `Back to ${versions[own[0]].from}`;
      mark.textContent = text;
      // A long program is a box that scrolls. It goes to what was changed, and the page stays where it is.
      const box = mark.closest('pre');
      if (changed && box && box.scrollHeight > box.clientHeight) {
        const line = mark.getBoundingClientRect(), seen = box.getBoundingClientRect();
        if (line.top < seen.top + 24 || line.bottom > seen.bottom - 24) box.scrollTo({ top: box.scrollTop + line.top - seen.top - box.clientHeight / 3, behavior: 'smooth' });
      }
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

  const toggle = (which: 'before' | 'after') => {
    const [player, other] = which === 'before' ? [before.current!, after.current!] : [after.current!, before.current!];
    if (!player.paused) return player.pause();
    if (other) other.currentTime = 0;
    player.play();
  };
  const heard = (which: 'before' | 'after') => ({
    onPlay: () => setPlaying(which),
    onPause: () => setPlaying((was) => was === which ? undefined : was),
    onEnded: (event: { currentTarget: HTMLAudioElement }) => { event.currentTarget.currentTime = 0; },
  });

  const step = (event: React.KeyboardEvent) => {
    const to = { ArrowRight: on + 1, ArrowLeft: on - 1, Home: 0, End: programs.length - 1 }[event.key];
    if (to === undefined) return;
    event.preventDefault();
    const n = (to + programs.length) % programs.length;
    open(n);
    root.current!.querySelectorAll<HTMLElement>('[role="tab"]')[n].focus();
  };
  const tab = (n: number) => ({
    type: 'button' as const, role: 'tab', 'aria-selected': n === on, 'aria-controls': `program-${programs[n].id}`, tabIndex: n === on ? 0 : -1, onClick: () => open(n),
  });

  return { root, before, after, on, version, versions, choose, resume, playing, now, setNow, toggle, heard, step, tab };
}
