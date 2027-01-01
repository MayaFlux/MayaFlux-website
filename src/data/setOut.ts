/** What a lesson says about a program, set out round its film. */
interface SetOut {
  /** The page with what was taken out of the text beside the code. */
  html: string;
  /** What is seen when it runs, as HTML, or nothing where the text is too short to share out. */
  intro?: string;
  /** What is said about each change, in their order. */
  changes: string[];
  /** Changes that are offered and have no film. */
  more: string[];
}

const plain = (html: string) => html.replace(/<[^>]+>/g, '').replace(/&lt;/g, '<').replace(/&gt;/g, '>').replace(/&quot;/g, '"').replace(/&#39;|&#x27;/g, "'").replace(/&amp;/g, '&');
const codes = (html: string) => [...html.matchAll(/<code[^>]*>(.*?)<\/code>/gs)].map(([, text]) => plain(text));

/** Take the first paragraph and the list of changes out of the text beside a program, and give each change to the film that shows it. */
export function setOut(html: string, id: string, films: { from: string; to: string }[]): SetOut {
  const as = { html, changes: films.map(() => ''), more: [] as string[] };
  const plate = html.indexOf(`id="program-${id}"`), open = '<div class="plate__says"', start = html.indexOf(open, plate);
  if (plate < 0 || start < 0) return as;
  // The text holds no other div.
  const from = html.indexOf('>', start) + 1, to = html.indexOf('</div>', from);
  let text = html.slice(from, to);

  const list = /<p>[^<]*hange one thing[^<]*<\/p>\s*<ul>(.*?)<\/ul>/s.exec(text);
  if (list && films.length) {
    const items = [...list[1].matchAll(/<li>(.*?)<\/li>/gs)].map(([, item]) => item.trim());
    const free = new Set(items.keys()), fresh = ({ from: old, to: made }: { from: string; to: string }, code: string) => (made.includes(code) && !old.includes(code)) || code.includes(made);
    // First those whose title has both what was there and what is there now.
    films.forEach((film, n) => {
      const item = [...free].find((at) => { const named = codes(items[at].split('</strong>')[0]); return named.some((code) => film.from.includes(code)) && named.some((code) => fresh(film, code)); })
        ?? [...free].find((at) => codes(items[at].split('</strong>')[0]).some((code) => fresh(film, code)))
        ?? [...free].find((at) => codes(items[at]).some((code) => fresh(film, code)));
      if (item === undefined) return;
      as.changes[n] = items[item];
      free.delete(item);
    });
    // Then a sentence in what is said about another.
    films.forEach((film, n) => {
      if (as.changes[n]) return;
      for (const [other, said] of as.changes.entries()) {
        const sentence = said.split(/(?<=\.) (?=\S)/).slice(1).find((part) => codes(part).some((code) => fresh(film, code)));
        if (!sentence) continue;
        as.changes[other] = said.replace(sentence, '').trim();
        as.changes[n] = sentence.replace(/^Then /, '');
        return;
      }
      // And one that names no number, in its place.
      const item = [...free][0];
      if (item === undefined) return;
      as.changes[n] = items[item];
      free.delete(item);
    });
    as.more = [...free].map((at) => items[at]);
    text = text.replace(list[0], '');
  }

  // As many sentences as fit beside a film. One that leads to a list stays with the list.
  const first = /^\s*<p>(.*?)<\/p>/s.exec(text);
  const sentences = first?.[1].split(/(?<=[.:]) (?=[A-Z<])/) ?? [];
  let many = 0;
  for (let length = 0; many < sentences.length && !sentences[many].endsWith(':'); many++) {
    length += plain(sentences[many]).length;
    if (many && length > 420) break;
  }
  const left = sentences.slice(many).join(' '), rest = (left && `<p>${left}</p>`) + (first ? text.slice(first[0].length).trim() : '');
  const shared = many > 0 && Boolean(rest);
  return { ...as, intro: shared ? `<p>${sentences.slice(0, many).join(' ')}</p>` : undefined, html: html.slice(0, from) + (shared ? rest : text) + html.slice(to) };
}
