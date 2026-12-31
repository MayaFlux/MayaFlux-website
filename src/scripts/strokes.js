// @ts-nocheck
// Single strokes, each recorded from the MayaFlux programs on the page. The figures say when one falls, how high and how loud. What is heard is the recording.
import { asset } from './asset.js';

const NAMES = {
  bronze: ['saron-291', 'saron-437', 'saron-1164', 'saron-1746', 'gong-72.75', 'string-291', 'string-437'],
  sitar: ['sitar-220.3', 'sitar-293.7', 'sitar-440.5'],
  drums: ['bass', 'tone', 'slap'].flatMap((touch) => [1, 2, 3, 4].map((n) => `${touch}-${n}`))
    .concat(['second-high', 'second-low'].flatMap((touch) => [1, 2, 3].map((n) => `${touch}-${n}`)), 'key-600'),
};
const strokes = {}, coming = {}, done = new Set();
let ac, out;

export const audio = () => {
  if (!ac) {
    ac = new AudioContext();
    out = ac.createDynamicsCompressor();
    out.connect(ac.destination);
  }
  ac.resume();
  return ac;
};

/** Fetches one set of strokes, once. A stroke that cannot be had is silent, and its figure still moves. */
const fetchSet = (set) => coming[set] ??= Promise.allSettled(NAMES[set].map(async (name) => {
  const answer = await fetch(asset(`/audio/onboarding/strokes/${name}.flac`));
  if (!answer.ok) throw new Error(name);
  strokes[name] = await new OfflineAudioContext(1, 1, 48000).decodeAudioData(await answer.arrayBuffer());
})).then(() => done.add(set));

/** The strokes come when their room is first seen, so that nothing has to be waited for at the first press. */
export const bring = (room, ...sets) => new IntersectionObserver(([seen], watch) => {
  if (!seen.isIntersecting) return;
  watch.disconnect();
  sets.forEach(fetchSet);
}).observe(room);

/** Does it at once if the strokes are here, and otherwise as soon as they are. Of several presses while waiting, the last counts. */
let waiting = 0;
export const withStrokes = (set, does) => {
  audio();
  const mine = ++waiting;
  if (done.has(set)) does();
  else fetchSet(set).then(() => mine === waiting && does());
};

/** Plays one recording at `when`, on the clock of the sound. Gives back its source, to be bent or stopped. */
export const play = (name, { when = 0, gain = 1, rate = 1, lasts } = {}) => {
  const c = audio(), t = Math.max(when, c.currentTime), source = c.createBufferSource(), loud = c.createGain();
  source.buffer = strokes[name] ?? null;
  source.playbackRate.value = rate;
  loud.gain.value = gain;
  if (lasts) loud.gain.setTargetAtTime(0, t + 0.75 * lasts, 0.08 * lasts);
  source.connect(loud).connect(out);
  source.start(t);
  if (lasts) source.stop(t + 1.25 * lasts);
  return source;
};

/** One of several takes, and never the same one twice running. */
const last = {};
export const playOne = (touch, takes, how) => {
  let n = 1 + Math.floor(Math.random() * takes);
  if (n === last[touch]) n = 1 + n % takes;
  last[touch] = n;
  return play(`${touch}-${n}`, how);
};

/** The recording made nearest to this pitch, moved the rest of the way. */
export const playAt = (body, hertz, { when, gain, lasts }) => {
  const pitches = Object.values(NAMES).flat().filter((name) => name.startsWith(`${body}-`)).map((name) => name.slice(body.length + 1));
  const near = pitches.reduce((a, b) => (Math.abs(Math.log(hertz / a)) <= Math.abs(Math.log(hertz / b)) ? a : b));
  return play(`${body}-${near}`, { when, gain, lasts, rate: hertz / near });
};
