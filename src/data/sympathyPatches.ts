// What each program of the shehnai and sitar card does, laid out as a patch. The boxes say what happens in plain words. They are not objects to look up.
import type { Box, Patch } from '../components/PatchChart.astro';

const pipe: Box[] = [
  { id: 'phrase', kind: 'message', says: 'the phrase', x: 10, y: 12 },
  { id: 'slide', says: 'slide to it', x: 10, y: 80 },
];
const last = (y: number): Box => ({ id: 'out', says: 'left and right', x: 10, y, w: 310 });

export const patches: Record<string, Patch> = {
  breath: {
    size: [330, 190],
    boxes: [
      { id: 'breath', kind: 'number', says: '1400', x: 40, y: 12, w: 70 },
      { id: 'reed', says: 'a reed on a cone', x: 40, y: 80 },
      { id: 'out', says: 'left and right', x: 40, y: 148 },
    ],
    cords: [['breath', 'reed'], ['reed', 'out', 'sound']],
  },
  bend: {
    size: [330, 258],
    boxes: [...pipe,
      { id: 'breath', says: 'how hard to blow', x: 150, y: 80 },
      { id: 'reed', says: 'a reed on a cone', x: 10, y: 148, w: 290 },
      last(216)],
    cords: [['phrase', 'slide'], ['phrase', 'breath'], ['slide', 'reed'], ['breath', 'reed'], ['reed', 'out', 'sound']],
  },
  string: {
    size: [330, 258],
    boxes: [
      { id: 'go', kind: 'bang', says: '', x: 40, y: 12 },
      { id: 'pluck', says: 'one pull', x: 40, y: 80 },
      { id: 'swing', says: 'one swing ago', x: 180, y: 80 },
      { id: 'string', says: 'both, a little softer', x: 40, y: 148, w: 254 },
      { id: 'out', says: 'left and right', x: 40, y: 216 },
    ],
    cords: [['go', 'pluck'], ['pluck', 'string', 'sound'], ['swing', 'string', 'sound', 225, 225], ['string', 'swing', 'sound', 280, 280], ['string', 'out', 'sound']],
  },
  bridge: {
    size: [330, 326],
    boxes: [
      { id: 'go', kind: 'bang', says: '', x: 40, y: 12 },
      { id: 'pluck', says: 'one pull', x: 40, y: 80 },
      { id: 'swing', says: 'one swing ago', x: 180, y: 80 },
      { id: 'string', says: 'both, a little softer', x: 40, y: 148, w: 254 },
      { id: 'touch', says: 'touching? then click', x: 40, y: 216, w: 254 },
      { id: 'out', says: 'left and right', x: 40, y: 284 },
    ],
    cords: [['go', 'pluck'], ['pluck', 'string', 'sound'], ['swing', 'string', 'sound', 225, 225], ['string', 'touch', 'sound'], ['touch', 'swing', 'sound', 286, 286], ['touch', 'out', 'sound']],
  },
  answer: {
    size: [330, 394],
    boxes: [...pipe,
      { id: 'reed', says: 'a reed on a cone', x: 10, y: 148 },
      { id: 'louder', says: 'louder than me?', x: 182, y: 216 },
      { id: 'strings', says: 'twelve strings', x: 182, y: 284, w: 138 },
      last(352)],
    cords: [['phrase', 'slide'], ['slide', 'reed'], ['reed', 'louder', 'sound', 130, 200], ['louder', 'strings'], ['strings', 'louder', 'sound', 312, 298], ['reed', 'out', 'sound', 30, 30], ['strings', 'out', 'sound']],
  },
};
patches.press = {
  size: [330, 394],
  boxes: [...patches.answer.boxes, { id: 'press', says: 'press the reed shut', x: 160, y: 80 }],
  cords: [...patches.answer.cords, ['strings', 'press', '', 317, 306], ['press', 'reed', '', 170, 110]],
};
patches.reply = {
  size: [330, 394],
  boxes: [...patches.press.boxes, { id: 'plucks', kind: 'message', says: 'when to pluck', x: 50, y: 216 }],
  cords: [...patches.press.cords, ['plucks', 'strings', '', 140, 196]],
};
patches.resonators = {
  size: [330, 394],
  boxes: [...patches.press.boxes.filter(({ id }) => id !== 'louder' && id !== 'strings'),
    { id: 'strings', says: '48 resonators', x: 182, y: 284, w: 138 }],
  cords: [['phrase', 'slide'], ['slide', 'reed'], ['reed', 'strings', 'sound', 130, 220], ['reed', 'out', 'sound', 30, 30], ['strings', 'out', 'sound'], ['strings', 'press', '', 317, 306], ['press', 'reed', '', 170, 110]],
};
