/** A moment of a recording keeps its colour wherever it goes: blue at the start, gold at the end. */
export const grainColour = (along: number) => {
  const t = Math.min(1, Math.max(0, along));
  return `oklch(${(0.56 + 0.3 * t).toFixed(3)} ${(0.17 - 0.03 * t).toFixed(3)} ${(275 + 170 * t).toFixed(1)})`;
};
