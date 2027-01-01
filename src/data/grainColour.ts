/** What a recording is put together from has a colour each, and a grain keeps the colour of the part it was cut from wherever it goes. */
export const partColours = ['#7b86ff', '#b07bff', '#e87be0', '#ff7f9d', '#ff8f5e', '#f7bd4f', '#a8d15a', '#4fd0b0'];

export const partAt = (along: number) => Math.min(partColours.length - 1, Math.max(0, Math.floor(along * partColours.length)));

export const grainColour = (along: number) => partColours[partAt(along)];
