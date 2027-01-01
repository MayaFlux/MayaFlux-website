import { useEffect, useRef, useState } from 'react';
import type React from 'react';

/** A program of a bench, and the one thing that is different in each other version of it. */
export interface Program { id: string; title: string; versions: { from?: string; to?: string }[] }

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
function mark(code: HTMLElement, { title, versions }: Program, terms: Record<string, number>, change: (version: number) => void) {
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
  for (const [word, expansion] of Object.entries(terms)) {
    const offset = code.textContent!.search(new RegExp(`(?<!\\w)${word}(?=\\()`));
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

  useEffect(() => {
    programs.forEach((program, n) => {
      const code = panel(n)?.querySelector<HTMLElement>('pre code');
      if (code) mark(code, program, terms, (changed) => {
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

  const toggle = (which: 'before' | 'after') => {
    const [player, other] = which === 'before' ? [before.current!, after.current!] : [after.current!, before.current!];
    if (!player.paused) return player.pause();
    other.currentTime = 0;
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
