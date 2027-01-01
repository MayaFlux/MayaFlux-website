/** What a recording is put together from has a colour each, and a grain keeps the colour of the part it was cut from wherever it goes. */
export const partColours = ['#7b86ff', '#b07bff', '#e87be0', '#ff7f9d', '#ff8f5e', '#f7bd4f', '#a8d15a', '#4fd0b0'];

export const partAt = (along: number) => Math.min(partColours.length - 1, Math.max(0, Math.floor(along * partColours.length)));

export const grainColour = (along: number) => partColours[partAt(along)];

/** The colour of one part of many: the eight above, and what lies between them. */
export const spread = (n: number, count: number) => {
  const at = n / Math.max(1, count - 1) * (partColours.length - 1), low = Math.floor(at), rest = at - low;
  const mix = [1, 3, 5].map((digit) => {
    const [a, b] = [partColours[low], partColours[Math.min(partColours.length - 1, low + 1)]].map((colour) => parseInt(colour.slice(digit, digit + 2), 16));
    return Math.round(a + (b - a) * rest).toString(16).padStart(2, '0');
  });
  return `#${mix.join('')}`;
};
