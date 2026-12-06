import { marked } from 'marked';

export function plainText(markup: string) {
  return markup.replace(/<[^>]+>/g, ' ')
    .replace(/&#(?:x([\da-f]+)|(\d+));/gi, (entity, hex, decimal) => {
      const codePoint = hex ? Number.parseInt(hex, 16) : Number(decimal);
      return codePoint <= 0x10ffff ? String.fromCodePoint(codePoint) : entity;
    })
    .replace(/&(?:amp|lt|gt|quot|apos|nbsp|rsquo|lsquo|rdquo|ldquo);/g, (entity) => ({
      '&amp;': '&', '&lt;': '<', '&gt;': '>', '&quot;': '"', '&apos;': "'", '&nbsp;': ' ',
      '&rsquo;': '’', '&lsquo;': '‘', '&rdquo;': '”', '&ldquo;': '“',
    })[entity] ?? entity)
    .replace(/(\p{L})'(?=\p{L})/gu, '$1’')
    .replace(/\s+/g, ' ').trim();
}

export function summaryHtml(body = '') {
  const tokens = marked.lexer(body.replace(/^import\s+.*;\s*$/gm, ''), { gfm: true });
  const summary = [];
  let remaining = 70;
  for (const token of tokens) {
    if (token.type === 'space' || token.type === 'hr') continue;
    const rendered = marked.parser([token]);
    const words = plainText(rendered).split(/\s+/).filter(Boolean);
    if (words.length > remaining) {
      if (remaining > 0) {
        const text = words.slice(0, remaining).join(' ')
          .replace(/&/g, '&amp;').replace(/</g, '&lt;').replace(/>/g, '&gt;');
        summary.push(`<p>${text}</p>`);
      }
      break;
    }
    summary.push(rendered);
    remaining -= words.length;
    if (!remaining) break;
  }
  return summary.join('').trim();
}

export function excerpt(text: string, limit = 160) {
  const characters = Array.from(text);
  if (characters.length <= limit) return text;
  const sliced = characters.slice(0, limit).join('');
  const boundary = characters[limit] === ' ' ? sliced.length : sliced.lastIndexOf(' ');
  return `${sliced.slice(0, boundary > 0 ? boundary : sliced.length).trimEnd()} …`;
}
