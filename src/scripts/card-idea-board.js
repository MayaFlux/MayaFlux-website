// @ts-nocheck
// The figures of the idea behind the board. The rules and the measurements are those of the MayaFlux program on the card.
// The browser only says when a bit begins, how fast and how loud. What is heard is the reading and what is seen is the film.
import { asset } from './asset.js';
import { audio } from './strokes.js';
import measured from '../data/boardMeasures.json';

const $ = (s) => document.querySelector(s);
const NS = 'http://www.w3.org/2000/svg';
const el = (parent, tag, attributes = {}, text) => {
  const made = document.createElementNS(NS, tag);
  for (const key in attributes) made.setAttribute(key, attributes[key]);
  if (text != null) made.textContent = text;
  parent.append(made);
  return made;
};
const clamp = (x, low, high) => Math.min(Math.max(x, low), high);

const HEARD = ['#f08a4b', '#e8c14e', '#62bfe0', '#c08be0', '#7ccf90'];
const SOUND = '#f4f2ef', DIM = '#a7a7a7', LINE = '#3a3a3a', CARD = '#1c1c1f';
const NAMES = { sound: ['loud', 'bright', 'high', 'rough', 'long'], film: ['moves', 'light', 'warm', 'detail', 'long'] };
const SHAPED = ['level', 'speed', 'place', 'part'];

// A row is where it begins, how long it lasts, and five measures as logarithms
const bits = (rows) => {
  const ordered = [0, 1, 2, 3, 4].map((m) => rows.map((row) => row[2 + m]).sort((a, b) => a - b));
  const rank = (m, log) => {
    const all = ordered[m], next = all.findIndex((one) => one >= log);
    if (next <= 0) return next ? 1 : 0;
    const gap = all[next] - all[next - 1];
    return (next - 1 + (gap ? (log - all[next - 1]) / gap : 1)) / (all.length - 1);
  };
  return { rank, ordered, all: rows.map(([from, lasts, ...logs]) => ({ from, lasts, logs, values: logs.map((log, m) => rank(m, log)) })) };
};
const SOUNDS = bits(measured.sounds), FILMS = bits(measured.films);
const kind = (card) => (card.film ? FILMS : SOUNDS);
const bit = (card) => kind(card).all[card.bit];

/** What a bit passes on once it was shaped: twice the speed is twice as high and half as long. */
const passed = (card, { level, speed, part }) => {
  const { logs, values } = bit(card), { rank } = kind(card), out = [...values];
  const move = (m, by) => { out[m] = rank(m, logs[m] + by); };
  if (card.film) { move(0, Math.log(speed)); move(1, Math.log(level)); }
  else { move(0, Math.log(level)); move(1, Math.log(speed)); move(2, Math.log(speed)); }
  move(4, Math.log(part / speed));
  return out;
};

// The reading, fetched when its room is first seen
let reading, coming;
const fetchReading = () => coming ??= fetch(asset('/audio/onboarding/board/reading.flac'))
  .then((answer) => { if (!answer.ok) throw new Error('reading'); return answer.arrayBuffer(); })
  .then((bytes) => new OfflineAudioContext(1, 1, 48000).decodeAudioData(bytes))
  .then((buffer) => { reading = buffer; }, () => {});
let out;
const say = ({ from, lasts }, { level, speed, place, part }, when) => {
  if (!reading) return undefined;
  const c = audio(), source = c.createBufferSource(), loud = c.createGain(), pan = c.createStereoPanner(), sec = lasts * part / speed;
  if (!out) { out = c.createGain(); out.gain.value = 0.9; out.connect(c.destination); }
  source.buffer = reading;
  source.playbackRate.value = speed;
  loud.gain.setValueAtTime(0, when);
  loud.gain.linearRampToValueAtTime(level, when + 0.006);
  loud.gain.setValueAtTime(level, Math.max(when + 0.006, when + sec - 0.006));
  loud.gain.linearRampToValueAtTime(0, when + sec);
  pan.pan.value = place * 2 - 1;
  source.connect(loud).connect(pan).connect(out);
  source.start(when, from, lasts * part);
  return source;
};

// The dance is one sheet of small pictures, eight to a second
const SHEET = { across: 13, wide: 160, tall: 120, count: 163, rate: 8 };
const dancer = (parent, x, y, wide, tall) => {
  const frame = el(parent, 'svg', { x, y, width: wide, height: tall, viewBox: '0 0 160 120', preserveAspectRatio: 'xMidYMid slice', style: 'overflow:hidden' });
  el(frame, 'image', { href: asset('/images/onboarding/board-dance.jpg'), width: 2080, height: 1560 });
  return (seconds) => {
    const n = clamp(Math.floor(seconds * SHEET.rate), 0, SHEET.count - 1);
    frame.setAttribute('viewBox', `${(n % SHEET.across) * SHEET.wide} ${Math.floor(n / SHEET.across) * SHEET.tall} 160 120`);
  };
};

// The board
{
  const W = 236, H = 124, svg = $('#idea-board'), told = $('#idea-boardsay');
  const cards = [
    { name: 'One', bit: measured.start[0], x: 60, y: 40 },
    { name: 'Two', bit: measured.start[2], x: 700, y: 70 },
    { name: 'Three', bit: measured.start[4], x: 90, y: 390 },
    { name: 'She', bit: 2, film: true, x: 560, y: 350 },
  ];
  // from, to, what is found (none for the sound itself), what it shapes
  const white = [[0, 1], [1, 2], [2, 0], [0, 3]], colour = [[1, 0, 1, 1], [0, 2, 1, 1], [2, 1, 4, 1], [0, 3, 0, 0], [3, 1, 0, 3]];
  let cords = [...white, ...colour], due = [], pulling = null, moving = null, timer = 0, raf = 0, sounding = [];
  const quiet = () => { for (const card of cards) { card.begins = card.ends = -1; card.shape = { level: 0.8, speed: 1, place: 0.5, part: 1 }; card.passes = bit(card).values; } };
  quiet();

  const outlet = (card, m) => [card.x + W, card.y + (m == null ? 16 : 38 + m * 18)];
  const inlet = (card, m) => [card.x, card.y + (m == null ? 16 : 38 + m * 18)];
  const hung = ([ax, ay], [bx, by]) => {
    const reach = clamp(Math.abs(bx - ax) / 2, 50, 150), sag = bx < ax ? 70 : 16;
    return `M${ax} ${ay}C${ax + reach} ${ay + sag} ${bx - reach} ${by + sag} ${bx} ${by}`;
  };

  const shapeOf = (to) => {
    const given = SHAPED.map((_, s) => {
      const all = cords.filter((cord) => cord[1] === to && cord[2] != null && cord[3] === s).map((cord) => cards[cord[0]].passes[cord[2]]);
      return all.length ? all.reduce((a, b) => a + b) / all.length : null;
    });
    return {
      level: given[0] == null ? 0.8 : 0.12 + 0.98 * given[0],
      speed: given[1] == null ? 1 : 2 ** ((given[1] - 0.5) * 3),
      place: given[2] ?? 0.5,
      part: given[3] == null ? 1 : 0.12 + 0.88 * given[3],
    };
  };

  const why = (to) => {
    const card = cards[to], cord = cords.find((one) => one[1] === to && one[2] != null);
    if (!cord) return `${card.name} ${card.film ? 'moves' : 'speaks'} as recorded.`;
    const { level, speed, place, part } = card.shape, does = [
      card.film ? `is ${level < 0.45 ? 'dim' : 'bright'}` : `is ${level < 0.45 ? 'quiet' : 'loud'}`,
      `goes at ${speed.toFixed(1)} times the speed`,
      `is over on the ${place < 0.5 ? 'left' : 'right'}`,
      `says ${part > 0.95 ? 'all of it' : `the first ${Math.round(part * 100)} in a hundred`}`,
    ][cord[3]];
    const from = cards[cord[0]], found = NAMES[from.film ? 'film' : 'sound'][cord[2]];
    return `${card.name} ${does}, from ${found === 'moves' ? 'how much' : `how ${found}`} ${from.name === 'She' ? 'she' : from.name}${found === 'moves' ? ' moved' : ' was'}.`;
  };

  const start = (which, at) => {
    const card = cards[which];
    card.shape = shapeOf(which);
    card.passes = passed(card, card.shape);
    card.begins = at;
    card.ends = at + bit(card).lasts * card.shape.part / card.shape.speed;
    if (!card.film) sounding.push(say(bit(card), card.shape, at));
    for (const [from, to, found] of cords) if (from === which && found == null) due.push([to, card.ends - 0.006]);
  };
  const ahead = () => {
    const now = audio().currentTime, soon = due.filter(([, at]) => at < now + 0.12).sort((a, b) => a[1] - b[1]);
    due = due.filter(([, at]) => at >= now + 0.12);
    for (const [which, at] of soon) if (at + 0.01 >= cards[which].ends) start(which, Math.max(at, now));
    if (!due.length && cards.every((card) => card.ends < now)) stop();
  };
  const stop = () => {
    clearInterval(timer);
    cancelAnimationFrame(raf);
    timer = 0;
    due = [];
    sounding.forEach((source) => { try { source?.stop(); } catch { /* It was over already. */ } });
    sounding = [];
    for (const card of cards) card.begins = card.ends = -1;
    show();
  };
  const press = async (which) => {
    audio();
    await fetchReading();
    due.push([which, Math.max(audio().currentTime + 0.05, cards[which].ends)]);
    if (!timer) { timer = setInterval(ahead, 40); ahead(); look(); }
  };

  let parts = [], drawn = [], last = '';
  const show = () => {
    const now = timer ? audio().currentTime : -2;
    cards.forEach((card, n) => {
      const going = now >= card.begins && now < card.ends, share = going ? (now - card.begins) / (card.ends - card.begins) : 0;
      const { box, bars, wave, seek, light } = parts[n];
      box.setAttribute('stroke', going ? SOUND : LINE);
      bars.forEach((bar, m) => { bar.setAttribute('width', 42 * card.passes[m]); bar.setAttribute('x', card.x + W - 10 - 42 * card.passes[m]); });
      wave?.forEach((one, i) => {
        const at = (i + 0.5) / wave.length;
        one.setAttribute('fill', going && at <= share * card.shape.part ? SOUND : DIM);
        one.setAttribute('opacity', at > card.shape.part ? 0.2 : 1);
      });
      seek?.(bit(card).from + share * bit(card).lasts * card.shape.part);
      light?.setAttribute('opacity', going ? clamp(card.shape.level, 0.12, 1) : 0.4);
      if (going && card.told !== card.begins) { card.told = card.begins; if (card.begins >= 0) last = why(n); }
    });
    cords.forEach((cord, i) => {
      const from = cards[cord[0]], going = now >= from.begins && now < from.ends, { path, bead } = drawn[i];
      path.setAttribute('opacity', going ? 1 : 0.55);
      path.setAttribute('stroke-width', cord[2] == null ? 2.5 : 1.2 + 4 * from.passes[cord[2]]);
      bead.setAttribute('visibility', going ? 'visible' : 'hidden');
      if (going) {
        const at = path.getPointAtLength(path.getTotalLength() * (now - from.begins) / (from.ends - from.begins));
        bead.setAttribute('cx', at.x);
        bead.setAttribute('cy', at.y);
      }
    });
    told.textContent = timer ? last : '';
  };
  const look = () => { show(); if (timer) raf = requestAnimationFrame(look); };

  /** How loud the reading is along one bit, once it is here. Until then the box is flat. */
  const waveOf = ({ from, lasts }) => Array.from({ length: 30 }, (_, i) => {
    if (!reading) return 0.05;
    const data = reading.getChannelData(0), rate = reading.sampleRate, low = Math.floor((from + lasts * i / 30) * rate), high = Math.floor((from + lasts * (i + 1) / 30) * rate);
    let most = 0;
    for (let s = low; s < high; s += 4) most = Math.max(most, Math.abs(data[s] ?? 0));
    return most;
  });

  const draw = () => {
    svg.replaceChildren();
    // Where a cord can be pressed lies under the boxes, so that a press on a box is always for the box
    const under = el(svg, 'g');
    parts = cards.map((card, n) => {
      const { x, y } = card, group = el(svg, 'g', { 'data-card': n, tabindex: 0, role: 'button', 'aria-label': `Start from ${card.name}`, style: 'cursor:grab;touch-action:none' });
      const box = el(group, 'rect', { x, y, width: W, height: H, rx: 6, fill: CARD, stroke: LINE });
      let wave, seek, light;
      if (card.film) {
        light = el(group, 'g');
        seek = dancer(light, x + 16, y + 8, 132, H - 16);
      } else {
        const peaks = waveOf(bit(card)), most = Math.max(...peaks, 0.2);
        wave = peaks.map((peak, i) => { const tall = Math.max(peak / most * 44, 1); return el(group, 'rect', { x: x + 18 + i * 4.3, y: y + H / 2 - tall, width: 3.2, height: tall * 2 }); });
      }
      const bars = HEARD.map((fill, m) => el(group, 'rect', { y: y + 35 + m * 18, height: 6, fill }));
      el(svg, 'text', { x, y: y - 10 }, card.name);
      return { box, bars, wave, seek, light };
    });
    drawn = cords.map(([from, to, found, shapes], i) => {
      const stroke = found == null ? SOUND : HEARD[found];
      const path = el(svg, 'path', { d: hung(outlet(cards[from], found), inlet(cards[to], found == null ? null : shapes)), fill: 'none', stroke, 'pointer-events': 'none' });
      const catcher = el(under, 'path', { d: path.getAttribute('d'), fill: 'none', stroke: 'transparent', 'stroke-width': 16, 'data-cord': i, style: 'cursor:pointer' });
      el(catcher, 'title', {}, 'Press to pull it out');
      return { path, bead: el(svg, 'circle', { r: found == null ? 6 : 5, fill: stroke, 'pointer-events': 'none' }) };
    });
    cards.forEach((card, n) => {
      const names = NAMES[card.film ? 'film' : 'sound'];
      [null, 0, 1, 2, 3, 4].forEach((m) => {
        const [cx, cy] = outlet(card, m);
        el(svg, 'circle', { cx, cy, r: m == null ? 8 : 7, fill: m == null ? SOUND : HEARD[m], 'pointer-events': 'none' });
        const catcher = el(svg, 'circle', { cx: cx + 4, cy, r: 10, fill: 'transparent', 'data-out': `${n} ${m ?? ''}`, style: 'cursor:crosshair;touch-action:none' });
        el(catcher, 'title', {}, m == null ? 'the sound itself' : names[m]);
        if (m != null) el(svg, 'text', { x: cx + 13, y: cy + 5, style: 'font-size:13px', 'pointer-events': 'none' }, names[m]);
      });
      [null, 0, 1, 2, 3].forEach((s) => {
        const [cx, cy] = inlet(card, s), cord = cords.find((one) => one[1] === n && one[2] != null && one[3] === s);
        el(svg, 'circle', { cx, cy, r: s == null ? 8 : 7, fill: s == null ? SOUND : cord ? HEARD[cord[2]] : '#55555a', 'pointer-events': 'none' });
        if (s != null) el(svg, 'text', { x: cx - 13, y: cy + 5, 'text-anchor': 'end', style: 'font-size:13px', 'pointer-events': 'none' }, s || !card.film ? SHAPED[s] : 'light');
      });
    });
    if (pulling) el(svg, 'path', { id: 'idea-pulled', d: '', fill: 'none', stroke: pulling.found == null ? SOUND : HEARD[pulling.found], 'stroke-width': 3, 'pointer-events': 'none' });
    show();
  };

  const point = (event) => { const at = new DOMPoint(event.clientX, event.clientY).matrixTransform(svg.getScreenCTM().inverse()); return [at.x, at.y]; };
  const cardAt = ([x, y], around = 18) => cards.findLastIndex((card) => x > card.x - around && x < card.x + W + around && y > card.y - around && y < card.y + H + around);
  const chosen = (name) => document.querySelectorAll('#idea-boardset button').forEach((button) => button.setAttribute('aria-pressed', button.dataset.c === name));

  svg.addEventListener('pointerdown', (event) => {
    const { out: from, cord } = event.target.dataset, at = point(event), card = event.target.closest('[data-card]');
    if (from) {
      const [n, m] = from.split(' ');
      pulling = { from: +n, found: m === '' ? null : +m };
    } else if (cord) {
      cords = cords.filter((_, i) => i !== +cord);
      chosen('');
    } else if (card) {
      const n = +card.dataset.card;
      moving = { n, by: [cards[n].x - at[0], cards[n].y - at[1]] };
      void press(n).then(() => { if (!moving && !pulling) draw(); });
    } else return;
    event.preventDefault();
    svg.setPointerCapture(event.pointerId);
    draw();
  });
  svg.addEventListener('pointermove', (event) => {
    if (pulling) $('#idea-pulled').setAttribute('d', hung(outlet(cards[pulling.from], pulling.found), point(event)));
    if (moving) {
      const at = point(event), card = cards[moving.n];
      card.x = clamp(at[0] + moving.by[0], 50, 950 - W);
      card.y = clamp(at[1] + moving.by[1], 24, 556 - H);
      draw();
    }
  });
  const let_go = (event) => {
    if (pulling && event.type === 'pointerup') {
      const at = point(event), to = cardAt(at), near = to < 0 ? 0 : SHAPED.map((_, s) => Math.hypot(at[0] - inlet(cards[to], s)[0], at[1] - inlet(cards[to], s)[1])).reduce((best, far, s, all) => (far < all[best] ? s : best), 0);
      const cord = pulling.found == null ? [pulling.from, to] : [pulling.from, to, pulling.found, near];
      if (to >= 0 && !cords.some((one) => String(one) === String(cord))) { cords.push(cord); chosen(''); }
    }
    if (pulling || moving) { pulling = moving = null; draw(); }
  };
  svg.addEventListener('pointerup', let_go);
  svg.addEventListener('pointercancel', let_go);
  svg.addEventListener('keydown', (event) => {
    const card = event.target.closest('[data-card]');
    if (!card || (event.key !== 'Enter' && event.key !== ' ')) return;
    event.preventDefault();
    void press(+card.dataset.card);
  });
  $('#idea-boardstop').addEventListener('click', stop);
  document.querySelectorAll('#idea-boardset button').forEach((button) => button.addEventListener('click', () => {
    cords = { white: [...white], all: [...white, ...colour], none: [] }[button.dataset.c];
    chosen(button.dataset.c);
    draw();
  }));
  draw();

  new IntersectionObserver(([seen], watch) => {
    if (!seen.isIntersecting) return;
    watch.disconnect();
    void fetchReading().then(draw);
  }).observe(svg);
  // It stops when its room is put away.
  const room = svg.closest('[data-view-panel]');
  if (room) new MutationObserver(() => { if (room.hidden) stop(); }).observe(room, { attributeFilter: ['hidden'] });
}

// How loud is loud
{
  const svg = $('#idea-loud'), slider = $('#idea-much'), told = $('#idea-muchsay');
  const loud = SOUNDS.ordered[0], moves = FILMS.ordered[0];
  const of = (all, share) => all[Math.round(share * (all.length - 1))];
  const X = (share) => 30 + share * 700, decibel = (log) => 20 * log / Math.LN10;
  let seek;
  const draw = () => {
    svg.replaceChildren();
    const share = slider.value / 100;
    [[loud, 'the voice', '#f08a4b', 60, decibel, -60, 0], [moves, 'the dance', '#8bbfe8', 200, Math.exp, 0, 20]].forEach(([all, name, fill, y, unit, low, high]) => {
      const now = of(all, share);
      el(svg, 'text', { x: 30, y: y - 28 }, name);
      all.forEach((log, i) => {
        const raw = X(clamp((unit(log) - low) / (high - low), 0, 1)), even = X(i / (all.length - 1));
        el(svg, 'path', { d: `M${raw} ${y - 14}V${y}L${even} ${y + 40}V${y + 54}`, fill: 'none', stroke: log === now ? SOUND : fill, 'stroke-width': log === now ? 3 : 1, opacity: log === now ? 1 : 0.4 });
      });
    });
    el(svg, 'text', { x: 30, y: 292 }, 'the least');
    el(svg, 'text', { x: 730, y: 292, 'text-anchor': 'end' }, 'the most');
    seek = dancer(svg, 770, 40, 210, 158);
    seek(FILMS.all.find(({ logs }) => logs[0] === of(moves, share)).from);
    const dB = decibel(of(loud, share));
    told.textContent = `${dB < -70 ? 'silence' : `${Math.round(dB)} decibels`.replace('-', '−')}, and ${Math.exp(of(moves, share)).toFixed(1)} steps of 255`;
  };
  slider.addEventListener('input', draw);
  $('#idea-muchplay').addEventListener('click', async () => {
    const c = audio(), share = slider.value / 100;
    await fetchReading();
    const heard = SOUNDS.all.find(({ logs }) => logs[0] === of(loud, share)), seen = FILMS.all.find(({ logs }) => logs[0] === of(moves, share)), at = c.currentTime + 0.03;
    say(heard, { level: 1, speed: 1, place: 0.5, part: 1 }, at);
    const run = () => { const into = c.currentTime - at; if (into < seen.lasts) { seek(seen.from + Math.max(into, 0)); requestAnimationFrame(run); } };
    run();
  });
  draw();
}

// The rounds of the film in the other room, as they were played: when each began, and how fast its first bit went
{
  const svg = $('#idea-rounds');
  const rounds = [[6.98, 1], [9.19, 1], [11.41, 1], [13.62, 1.1], [15.81, 1.1], [17.3, 1.1], [18.78, 1.1], [20.93, 0.61], [23.8, 0.61], [25.87, 1.62], [27.05, 1.62], [29.03, 0.61], [31.9, 0.61], [33.97, 1.62], [35.15, 1.62], [37.05, 0.61], [39.84, 0.61], [41.82, 1.62], [42.91]];
  const X = (at) => 10 + (at - 6.98) / (42.91 - 6.98) * 980;
  el(svg, 'line', { x1: 10, x2: 990, y1: 210, y2: 210, stroke: LINE });
  rounds.slice(0, -1).forEach(([at, speed], i) => {
    const tall = speed * 105;
    el(svg, 'rect', { x: X(at), y: 210 - tall, width: X(rounds[i + 1][0]) - X(at) - 4, height: tall, rx: 3, fill: i < 3 ? '#3d4650' : '#8bbfe8', opacity: i < 3 ? 1 : 0.85 });
  });
  el(svg, 'text', { x: 10, y: 238 }, 'only white cords');
  el(svg, 'text', { x: X(13.62), y: 238 }, 'then what they pass to each other');
}
