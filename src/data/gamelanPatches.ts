// What each program of the Pure Data page does, laid out as a patch. The boxes say what happens in plain words. They are not Pure Data objects.
import type { Patch } from '../components/PatchChart.astro';

const pitches = ['250', '291', '331', '383', '439', '500'];
const row = (y: number) => pitches.map((says, i) => ({ id: `key${i}`, says, x: 10 + i * 54, y, w: 46 }));
const each = <T,>(what: (key: string, i: number) => T) => pitches.map((_, i) => what(`key${i}`, i));

export const patches: Record<string, Patch> = {
  bell: {
    size: [330, 190],
    boxes: [
      { id: 'go', kind: 'bang', says: '', x: 40, y: 12 },
      { id: 'bell', says: 'a bell at 250', x: 40, y: 80 },
      { id: 'out', says: 'left and right', x: 40, y: 148 },
    ],
    cords: [['go', 'bell'], ['bell', 'out', 'sound']],
  },
  again: {
    size: [330, 258],
    boxes: [
      { id: 'wait', says: 'every 0.62', x: 40, y: 12 },
      { id: 'list', kind: 'message', says: '0.15 0.05 0.1', x: 40, y: 80 },
      { id: 'bell', says: 'a bell at 250', x: 40, y: 148 },
      { id: 'out', says: 'left and right', x: 40, y: 216 },
      { id: 'note', kind: 'comment', says: 'the next one,', x: 180, y: 74 },
      { id: 'note2', kind: 'comment', says: 'round and round', x: 180, y: 90 },
    ],
    cords: [['wait', 'list'], ['list', 'bell'], ['bell', 'out', 'sound']],
  },
  tones: {
    size: [330, 326],
    boxes: [
      { id: 'wait', says: 'every 0.62', x: 40, y: 12 },
      { id: 'list', kind: 'message', says: '250 331 291 331', x: 40, y: 80 },
      { id: 'tune', says: '1. retune', x: 40, y: 148 },
      { id: 'hit', says: '2. strike', x: 180, y: 148 },
      { id: 'bell', says: 'a bell', x: 40, y: 216, w: 236 },
      { id: 'out', says: 'left and right', x: 40, y: 284 },
    ],
    cords: [['wait', 'list'], ['list', 'tune'], ['list', 'hit'], ['tune', 'bell'], ['hit', 'bell'], ['bell', 'out', 'sound']],
  },
  key: {
    size: [330, 394],
    boxes: [
      { id: 'wait', says: 'every 0.62', x: 40, y: 12 },
      { id: 'list', kind: 'message', says: '250 331 291 331', x: 40, y: 80 },
      { id: 'tune', says: '1. retune', x: 40, y: 148 },
      { id: 'hit', says: '2. strike', x: 180, y: 148 },
      { id: 'bar', kind: 'message', says: '1 2.34 2.76 4.75 5.08 5.91', x: 40, y: 216, w: 236 },
      { id: 'bell', says: 'a bronze bar', x: 18, y: 284, w: 294 },
      { id: 'out', says: 'left and right', x: 40, y: 352 },
    ],
    cords: [['wait', 'list'], ['list', 'tune'], ['list', 'hit'], ['tune', 'bell', 'side-left'], ['hit', 'bell', 'side-right'], ['bar', 'bell'], ['bell', 'out', 'sound']],
  },
  row: {
    size: [330, 326],
    boxes: [
      { id: 'wait', says: 'every 0.62', x: 100, y: 12 },
      { id: 'list', kind: 'message', says: '0 2 1 2 0 2 1 2 …', x: 80, y: 80 },
      { id: 'hit', says: 'strike that key', x: 90, y: 148 },
      ...row(216),
      { id: 'out', says: 'left and right', x: 10, y: 284, w: 316 },
    ],
    cords: [['wait', 'list'], ['list', 'hit'], ...each((key) => ['hit', key] as const), ...each((key) => [key, 'out', 'sound'] as const)],
  },
  hand: {
    size: [330, 326],
    boxes: [
      { id: 'wait', says: 'every 0.62', x: 100, y: 12 },
      { id: 'list', kind: 'message', says: '0 2 1 2 0 2 1 2 …', x: 80, y: 80 },
      { id: 'stop', says: '1. stop them all', x: 10, y: 148 },
      { id: 'hit', says: '2. strike that key', x: 172, y: 148 },
      ...row(216),
      { id: 'out', says: 'left and right', x: 10, y: 284, w: 316 },
    ],
    cords: [['wait', 'list'], ['list', 'stop'], ['list', 'hit'], ...each((key) => ['stop', key] as const), ...each((key) => ['hit', key] as const), ...each((key) => [key, 'out', 'sound'] as const)],
  },
  gong: {
    size: [330, 326],
    boxes: [
      { id: 'wait', says: 'every 0.62', x: 40, y: 12 },
      { id: 'list', kind: 'message', says: '0 2 1 2 0 2 1 2 …', x: 20, y: 80 },
      { id: 'hit', says: 'stop, then strike', x: 20, y: 148 },
      { id: 'row', says: 'a row of six keys', x: 20, y: 216 },
      { id: 'round', says: 'every 16 × 0.62', x: 186, y: 12 },
      { id: 'gong', says: 'a gong', x: 216, y: 216, w: 80 },
      { id: 'out', says: 'left and right', x: 20, y: 284, w: 276 },
    ],
    cords: [['wait', 'list'], ['list', 'hit'], ['hit', 'row'], ['round', 'gong'], ['row', 'out', 'sound'], ['gong', 'out', 'sound']],
  },
};

const lead: Patch = {
  size: [880, 500],
  boxes: [
    { id: 'call', kind: 'message', says: '1 2 3 4', x: 150, y: 12, w: 90 },
    { id: 'arrows', kind: 'message', says: '↑ ↓', x: 355, y: 12, w: 70 },
    { id: 'space', kind: 'message', says: 'Space', x: 480, y: 12, w: 80 },
    { id: 'pace', kind: 'number', says: '0.5', x: 355, y: 82, w: 70 },
    { id: 'last', says: 'slow down, and stop at the gong', x: 480, y: 82 },
    { id: 'list', kind: 'message', says: '0 2 1 2 0 2 1 2 3 4 3 2 1 3 2 1', x: 240, y: 152, w: 300 },
    { id: 'fourth', says: 'every fourth', x: 420, y: 226 },
    { id: 'fill', says: 'as many as fit', x: 550, y: 226 },
    { id: 'first', says: 'the first note', x: 690, y: 226 },
    { id: 'gate', says: 'whoever was called, from the last gong on', x: 150, y: 300, w: 510 },
    { id: 'hand', kind: 'message', says: 'A S D F G H', x: 10, y: 300, w: 112 },
    { id: 'middle', says: 'middle row', x: 150, y: 376, w: 105 },
    { id: 'low', says: 'low row', x: 285, y: 376, w: 105 },
    { id: 'pots', says: 'pots', x: 420, y: 376, w: 105 },
    { id: 'quick', says: 'quick row', x: 555, y: 376, w: 105 },
    { id: 'gong', says: 'gong', x: 745, y: 376, w: 105 },
    { id: 'out', says: 'left and right', x: 150, y: 456, w: 700 },
  ],
  cords: [
    ['call', 'gate'], ['arrows', 'pace'], ['pace', 'list'], ['space', 'last'], ['last', 'list'],
    ['list', 'gate'], ['list', 'fourth', '', 440], ['list', 'fill', '', 490], ['list', 'first', '', 530],
    ['fourth', 'gate'], ['fill', 'gate'], ['first', 'gate'], ['first', 'gong'], ['hand', 'middle'],
    ...['middle', 'low', 'pots', 'quick'].map((to) => ['gate', to] as const),
    ...['middle', 'low', 'pots', 'quick', 'gong'].map((from) => [from, 'out', 'sound'] as const),
  ],
};
patches.keys = lead;
patches.seen = {
  size: [880, 580],
  boxes: [...lead.boxes.map((box) => (box.id === 'out' ? { ...box, w: 330 } : box)),
    { id: 'dots', says: 'a dot for each, bright and fading', x: 510, y: 456, w: 340 },
    { id: 'window', says: 'the window', x: 510, y: 536, w: 340 }],
  cords: [...lead.cords.filter(([, to]) => to !== 'out'),
    ...['middle', 'low', 'pots', 'quick', 'gong'].flatMap((from, i) => {
      const left = lead.boxes.find(({ id }) => id === from)!.x;
      return [[from, 'out', 'sound', left + 12, 162 + 76 * i], [from, 'dots', '', left + 93, 530 + 76 * i]] as const;
    }),
    ['dots', 'window']],
};
