// What each program of the card about an uneven pulse does, laid out as a patch. The boxes say what happens in plain words, except the first line, which is a fexpr~ as it would be typed.
import type { Patch } from '../components/PatchChart.astro';

const swings = ['76', '312', '497', '668', '905'];
const five = (y: number) => swings.map((says, i) => ({ id: `swing${i}`, says, x: 10 + i * 62, y, w: 52 }));
const each = <T,>(what: (swing: string) => T) => swings.map((_, i) => what(`swing${i}`));
const line = '0.02*$x1 + 1.99764*$y1[-1] - 0.99931*$y1[-2]';

export const patches: Record<string, Patch> = {
  line: {
    size: [510, 190],
    boxes: [
      { id: 'hit', says: 'a click, once a second', x: 20, y: 12 },
      { id: 'line', says: `fexpr~ ${line}`, x: 20, y: 80, w: 470 },
      { id: 'out', says: 'left and right', x: 20, y: 148 },
    ],
    cords: [['hit', 'line', 'sound'], ['line', 'out', 'sound']],
  },
  tight: {
    size: [510, 214],
    boxes: [
      { id: 'hit', says: 'a tap, soft or hard', x: 20, y: 12 },
      { id: 'line', says: `fexpr~ ${line}`, x: 20, y: 80, w: 470 },
      { id: 'more', says: '- 0.01*$y1[-1]*$y1[-1]*$y1[-1]', x: 20, y: 104, w: 470 },
      { id: 'out', says: 'left and right', x: 20, y: 172 },
    ],
    cords: [['hit', 'line', 'sound'], ['more', 'out', 'sound']],
  },
  skin: {
    size: [330, 326],
    boxes: [
      { id: 'hit', says: 'soft or hard', x: 100, y: 12 },
      ...five(100),
      { id: 'sum', says: '+', x: 10, y: 190, w: 300 },
      { id: 'out', says: 'left and right', x: 100, y: 268 },
    ],
    cords: [...each((s) => ['hit', s] as const), ...each((s) => [s, 'sum', 'sound'] as const), ['sum', 'out', 'sound']],
  },
  hand: {
    size: [330, 394],
    boxes: [
      { id: 'next', says: 'the next touch', x: 100, y: 12 },
      { id: 'touch', kind: 'message', says: 'bass  tone  slap', x: 90, y: 80 },
      { id: 'press', says: 'how long, how rough, where', x: 58, y: 148 },
      ...five(224),
      { id: 'sum', says: '+', x: 10, y: 292, w: 300 },
      { id: 'out', says: 'left and right', x: 100, y: 360 },
    ],
    cords: [['next', 'touch'], ['touch', 'press'], ...each((s) => ['press', s] as const), ...each((s) => [s, 'sum', 'sound'] as const), ['sum', 'out', 'sound']],
  },
  count: {
    size: [330, 258],
    boxes: [
      { id: 'count', says: 'count to 9231', x: 40, y: 12 },
      { id: 'touch', kind: 'message', says: 'tone  tone  slap', x: 40, y: 80 },
      { id: 'skin', says: 'the skin', x: 40, y: 148 },
      { id: 'out', says: 'left and right', x: 40, y: 216 },
      { id: 'note', kind: 'comment', says: 'samples, and again', x: 184, y: 17 },
    ],
    cords: [['count', 'touch'], ['touch', 'skin'], ['skin', 'out', 'sound']],
  },
  uneven: {
    size: [330, 258],
    boxes: [
      { id: 'count', says: 'count that far', x: 40, y: 12, w: 270 },
      { id: 'touch', kind: 'message', says: 'tone  tone  slap', x: 20, y: 80 },
      { id: 'far', kind: 'message', says: '22  34  44', x: 204, y: 80 },
      { id: 'skin', says: 'the skin', x: 40, y: 148 },
      { id: 'out', says: 'left and right', x: 40, y: 216 },
    ],
    cords: [['count', 'touch', '', 80, 80], ['count', 'far', '', 230, 230], ['far', 'count', '', 280, 280], ['touch', 'skin'], ['skin', 'out', 'sound']],
  },
  strokes: {
    size: [330, 326],
    boxes: [
      { id: 'count', says: 'count that far', x: 20, y: 12, w: 292 },
      { id: 'strokes', says: 'count strokes, to 12', x: 20, y: 80, w: 172 },
      { id: 'far', kind: 'message', says: '22  34  44', x: 214, y: 80 },
      { id: 'touch', kind: 'message', says: 'the line', x: 20, y: 148 },
      { id: 'beat', says: '0 3 6 9', x: 122, y: 148 },
      { id: 'skin', says: 'the skin', x: 20, y: 216 },
      { id: 'low', says: 'a low one', x: 122, y: 216 },
      { id: 'out', says: 'left and right', x: 20, y: 284, w: 180 },
    ],
    cords: [['count', 'strokes', '', 60, 60], ['count', 'far', '', 238, 238], ['far', 'count', '', 288, 288], ['strokes', 'touch'], ['strokes', 'beat'], ['touch', 'skin'], ['beat', 'low'], ['skin', 'out', 'sound'], ['low', 'out', 'sound']],
  },
  across: {
    size: [330, 394],
    boxes: [
      { id: 'count', says: 'count that far', x: 20, y: 12, w: 292 },
      { id: 'strokes', says: 'count strokes, to 12', x: 20, y: 80, w: 172 },
      { id: 'far', kind: 'message', says: '22  34  44', x: 214, y: 80 },
      { id: 'touch', kind: 'message', says: 'the line', x: 20, y: 148 },
      { id: 'beat', says: '0 3 6 9', x: 122, y: 148 },
      { id: 'skin', says: 'the skin', x: 20, y: 216 },
      { id: 'low', says: 'a low one', x: 240, y: 216, w: 84 },
      { id: 'way', says: 'from one ear to the other', x: 20, y: 284, w: 206 },
      { id: 'out', says: 'left and right', x: 20, y: 352, w: 292 },
    ],
    cords: [['count', 'strokes', '', 60, 60], ['count', 'far', '', 238, 238], ['far', 'count', '', 288, 288], ['strokes', 'touch'], ['strokes', 'beat'], ['touch', 'skin'], ['beat', 'low'], ['skin', 'way', 'sound'], ['way', 'out', 'sound'], ['low', 'out', 'sound', 282, 282], ['far', 'way', '', 222, 206]],
  },
  heat: {
    size: [330, 394],
    boxes: [
      { id: 'count', says: 'count that far', x: 20, y: 12, w: 292 },
      { id: 'strokes', says: 'count strokes, to 12', x: 20, y: 80, w: 172 },
      { id: 'far', says: '22 34 44, less', x: 204, y: 80, w: 116 },
      { id: 'touch', kind: 'message', says: 'the line', x: 20, y: 148 },
      { id: 'beat', says: '0 3 6 9', x: 122, y: 148 },
      { id: 'skin', says: 'the skin', x: 20, y: 216 },
      { id: 'low', says: 'a low one', x: 240, y: 216, w: 84 },
      { id: 'way', says: 'from one ear to the other', x: 20, y: 284, w: 206 },
      { id: 'out', says: 'left and right', x: 20, y: 352, w: 292 },
    ],
    cords: [['count', 'strokes', '', 60, 60], ['count', 'far', '', 238, 238], ['far', 'count', '', 288, 288], ['strokes', 'touch'], ['strokes', 'beat'], ['touch', 'skin'], ['beat', 'low'], ['skin', 'way', 'sound'], ['way', 'out', 'sound'], ['low', 'out', 'sound', 282, 282], ['far', 'way', '', 222, 206]],
  },
  between: {
    size: [330, 326],
    boxes: [
      { id: 'gap', says: 'count that far', x: 10, y: 12, w: 310 },
      { id: 'strokes', says: 'count strokes', x: 10, y: 80, w: 118 },
      { id: 'bit', says: 'is there room now?', x: 150, y: 80, w: 170 },
      { id: 'first', says: 'the first', x: 10, y: 160 },
      { id: 'low', says: 'the low', x: 102, y: 160 },
      { id: 'yes', kind: 'message', says: 'yes: slap', x: 186, y: 134, w: 90 },
      { id: 'no', kind: 'message', says: 'no: tone', x: 234, y: 172, w: 86 },
      { id: 'second', says: 'the second', x: 190, y: 224, w: 130 },
      { id: 'out', says: 'left and right', x: 10, y: 288, w: 310 },
    ],
    cords: [['gap', 'strokes', '', 60, 60], ['gap', 'bit', '', 235, 235], ['strokes', 'first'], ['strokes', 'low', '', 110, 130], ['bit', 'yes', '', 216, 216], ['bit', 'no', '', 300, 300], ['yes', 'second', '', 206, 206], ['no', 'second', '', 280, 280], ['first', 'out', 'sound'], ['low', 'out', 'sound'], ['second', 'out', 'sound']],
  },
  drift: {
    size: [330, 326],
    boxes: [
      { id: 'gap', says: 'count that far', x: 10, y: 12, w: 310 },
      { id: 'strokes', says: 'count strokes', x: 10, y: 80, w: 118 },
      { id: 'bit', says: 'is there room now?', x: 150, y: 80, w: 170 },
      { id: 'first', says: 'the first', x: 10, y: 160 },
      { id: 'low', says: 'the low', x: 102, y: 160 },
      { id: 'yes', kind: 'message', says: 'yes: slap', x: 186, y: 134, w: 90 },
      { id: 'no', kind: 'message', says: 'no: tone', x: 234, y: 172, w: 86 },
      { id: 'wants', says: 'how much it wants', x: 150, y: 104, w: 170 },
      { id: 'second', says: 'the second', x: 190, y: 224, w: 130 },
      { id: 'out', says: 'left and right', x: 10, y: 288, w: 310 },
    ],
    cords: [['gap', 'strokes', '', 60, 60], ['gap', 'bit', '', 235, 235], ['strokes', 'first'], ['strokes', 'low', '', 110, 130], ['bit', 'yes', '', 216, 216], ['bit', 'no', '', 300, 300], ['yes', 'second', '', 206, 206], ['no', 'second', '', 280, 280], ['first', 'out', 'sound'], ['low', 'out', 'sound'], ['second', 'out', 'sound']],
  },
  listens: {
    size: [330, 394],
    boxes: [
      { id: 'first', says: 'the first', x: 10, y: 12, w: 100 },
      { id: 'second', says: 'the second', x: 220, y: 12, w: 100 },
      { id: 'one', says: 'how loud?', x: 10, y: 92, w: 100 },
      { id: 'two', says: 'how loud?', x: 220, y: 92, w: 100 },
      { id: 'over', says: 'has the second come out on top?', x: 38, y: 172, w: 254 },
      { id: 'iron', says: 'iron', x: 140, y: 252, w: 50 },
      { id: 'out', says: 'left and right', x: 10, y: 332, w: 310 },
      { id: 'note', kind: 'comment', says: 'all of it, and', x: 116, y: 17 },
    ],
    cords: [['first', 'one', 'sound'], ['second', 'two', 'sound'], ['one', 'over', '', 80, 80], ['two', 'over', '', 250, 250], ['over', 'iron'], ['iron', 'out', 'sound']],
  },
  ring: {
    size: [330, 326],
    boxes: [
      { id: 'gap', says: 'count that far', x: 10, y: 12, w: 310 },
      { id: 'swell', says: 'swell and sink', x: 10, y: 80, w: 138 },
      { id: 'ebb', says: 'what it leaves', x: 172, y: 114, w: 148 },
      { id: 'first', says: '740, bent a hair', x: 10, y: 170, w: 138 },
      { id: 'second', says: '740, half a hair', x: 172, y: 170, w: 148 },
      { id: 'sum', says: '+', x: 10, y: 226, w: 310 },
      { id: 'out', says: 'left and right', x: 10, y: 290, w: 310 },
    ],
    cords: [['gap', 'swell', 'sound'], ['swell', 'ebb', 'sound', 130, 186], ['swell', 'first', 'sound'], ['ebb', 'second', 'sound'], ['first', 'sum', 'sound'], ['second', 'sum', 'sound'], ['sum', 'out', 'sound']],
  },
  clash: {
    size: [330, 326],
    boxes: [
      { id: 'gap', says: 'count that far', x: 10, y: 12, w: 310 },
      { id: 'tap1', says: 'done: hit', x: 10, y: 80, w: 138 },
      { id: 'tap2', says: 'half way: hit', x: 172, y: 80, w: 148 },
      { id: 'high1', says: '1130, bent a hair', x: 10, y: 158, w: 152 },
      { id: 'high2', says: '1130, half a hair', x: 170, y: 158, w: 150 },
      { id: 'sum', says: '+', x: 10, y: 226, w: 310 },
      { id: 'out', says: 'left and right', x: 10, y: 290, w: 310 },
    ],
    cords: [['gap', 'tap1'], ['gap', 'tap2'], ['tap1', 'high1'], ['tap2', 'high2'], ['high1', 'sum', 'sound'], ['high2', 'sum', 'sound'], ['sum', 'out', 'sound']],
  },
  three: {
    size: [330, 258],
    boxes: [
      { id: 'a', says: 'ring', x: 10, y: 12, w: 94 },
      { id: 'b', says: 'clash', x: 118, y: 12, w: 94 },
      { id: 'c', says: 'high', x: 226, y: 12, w: 94 },
      { id: 'wa', says: 'across', x: 10, y: 114, w: 94 },
      { id: 'wb', says: 'across', x: 118, y: 114, w: 94 },
      { id: 'wc', says: 'across', x: 226, y: 114, w: 94 },
      { id: 'out', says: 'left and right', x: 10, y: 216, w: 310 },
    ],
    cords: [['a', 'wa', 'sound'], ['b', 'wb', 'sound'], ['c', 'wc', 'sound'], ['wa', 'out', 'sound'], ['wb', 'out', 'sound'], ['wc', 'out', 'sound']],
  },
};
