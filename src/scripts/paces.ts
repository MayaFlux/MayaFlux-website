// The runs of "The rest of the place", as logged while it was filmed (src/data/paces.json), and how they are drawn. Seconds throughout.
export type Lane = { from: number[]; to: number[]; tall?: number[] };
export const LANES = ['string', 'ahead', 'picture', 'left', 'right', 'cells', 'broken'] as const;
export type LaneName = (typeof LANES)[number];

const MOST = 5400; // steps a second, a little over the most the string takes

export function lanesOf(log: Record<string, number | number[]>): Record<LaneName, Lane> {
  return Object.fromEntries(LANES.map((name) => {
    const row = log[name] as number[], lane: Lane = { from: [], to: [] };
    let at = 0;
    for (let i = 0; i < row.length; i += 2) {
      if (name === 'string') {
        lane.from.push(at / 1e4);
        lane.to.push((at += row[i]) / 1e4);
        (lane.tall ??= []).push(row[i + 1]);
      } else {
        lane.from.push((at += row[i]) / 1e4);
        lane.to.push((at += row[i + 1]) / 1e4);
      }
    }
    return [name, lane];
  })) as Record<LaneName, Lane>;
}

/** The last run that had begun by then, or -1. */
export function lastBy(lane: Lane, at: number) {
  let low = 0, high = lane.from.length;
  while (low < high) {
    const mid = (low + high) >> 1;
    if (lane.from[mid] <= at) low = mid + 1;
    else high = mid;
  }
  return low - 1;
}

/** Steps a second that the string took over a stretch of time. */
export function stepsOver(lane: Lane, from: number, to: number) {
  let steps = 0, time = 0;
  for (let i = Math.max(0, lastBy(lane, from)); i < lane.from.length && lane.from[i] < to; ++i) {
    steps += lane.tall![i];
    time += lane.to[i] - lane.from[i];
  }
  return time ? steps / time : 0;
}

/** The runs between two moments as a path, 1000 wide and 20 high. What would be too thin to see is drawn 1.5 wide. */
export function pathOf(lane: Lane, from: number, to: number) {
  const x = (at: number) => ((at - from) / (to - from)) * 1000;
  let path = '';
  if (lane.tall) {
    const span = Math.max((to - from) / 250, 1 / 60);
    for (let at = Math.floor(from / span) * span; at < to; at += span) {
      const high = Math.min(1, stepsOver(lane, at, at + span * 0.99) / MOST) * 20;
      if (high) path += `M${x(at).toFixed(1)} 20v${(-high).toFixed(1)}H${(x(at + span) + 0.3).toFixed(1)}V20z`;
    }
    return path;
  }
  let begin = NaN, end = NaN;
  const put = () => { if (end >= begin) path += `M${begin.toFixed(1)} 2H${end.toFixed(1)}V18H${begin.toFixed(1)}z`; };
  for (let i = Math.max(0, lastBy(lane, from)); i < lane.from.length && lane.from[i] < to; ++i) {
    const a = x(lane.from[i]), b = Math.max(x(lane.to[i]), a + 1.5);
    if (a - end < 0.8) { end = Math.max(end, b); continue; }
    put();
    begin = a;
    end = b;
  }
  put();
  return path;
}
