function wireCopyButtons() {
  for (const block of document.querySelectorAll('pre code')) {
    const pre = block.parentElement;
    if (!pre) continue;
    const button = document.createElement('button');
    button.type = 'button';
    button.className = 'copy-btn';
    button.textContent = 'copy';
    button.addEventListener('click', async () => {
      try {
        await navigator.clipboard.writeText(block.textContent ?? '');
        button.textContent = 'copied';
      } catch {
        button.textContent = 'copy failed';
      }
      setTimeout(() => button.textContent = 'copy', 1500);
    });
    pre.style.position = 'relative';
    pre.append(button);
  }
}

function wireCollapsibles() {
  const cards = [...document.querySelectorAll<HTMLElement>('.collapsible')];
  for (const [index, card] of cards.entries()) {
    const header = card.querySelector<HTMLElement>('.collapsible-header');
    const body = card.querySelector<HTMLElement>('.collapsible-body');
    if (!header || !body) continue;
    body.id ||= `collapsible-panel-${index + 1}`;
    const button = document.createElement('button');
    button.type = 'button';
    button.className = 'collapsible-toggle';
    button.setAttribute('aria-controls', body.id);
    button.setAttribute('aria-expanded', 'false');
    button.setAttribute('aria-label', header.querySelector('h2, h3, h4')?.textContent?.trim() || 'Toggle details');
    header.append(button);

    card.addEventListener('click', (event) => {
      const target = event.target;
      if (!(target instanceof Element)) return;
      if (target !== button && target.closest('a, button, details, input, select, textarea, audio, video')) return;
      if (target !== button && document.getSelection()?.toString()) return;
      const open = !card.classList.contains('open');
      for (const other of cards) {
        const active = other === card && open;
        other.classList.toggle('open', active);
        other.querySelector('.collapsible-toggle')?.setAttribute('aria-expanded', String(active));
      }
    });
  }
}

// The Astro dev server does not run the static article build.
function createDevOutline(article: HTMLElement) {
  const headings = [...article.querySelectorAll<HTMLElement>('h1, h2, h3')]
    .filter((heading) => !heading.closest('.collapsible-body') && heading.textContent?.trim());
  const headingSet = new Set<Element>(headings);
  const reservedIds = new Set(headings.map((heading) => heading.id).filter(Boolean));
  const usedIds = new Set([...document.querySelectorAll('[id]')]
    .filter((element) => !headingSet.has(element))
    .map((element) => element.id));
  const list = document.createElement('ul');
  for (const heading of headings) {
    const base = heading.id || heading.textContent!.trim().toLowerCase().replace(/[^\w]+/g, '-');
    let id = base;
    let suffix = 2;
    while (usedIds.has(id) || (id !== heading.id && reservedIds.has(id))) id = `${base}-${suffix++}`;
    heading.id = id;
    usedIds.add(id);
    const item = document.createElement('li');
    item.style.paddingLeft = heading.tagName === 'H3' ? '1rem' : heading.tagName === 'H2' ? '0.5rem' : '0';
    const link = document.createElement('a');
    link.href = `#${encodeURIComponent(id)}`;
    link.textContent = heading.textContent;
    item.append(link);
    list.append(item);
  }
  return list;
}

function wireOutline() {
  const article = document.querySelector('article');
  const panel = document.querySelector('.toc-panel');
  const sidebar = document.querySelector<HTMLElement>('.toc-sidebar');
  const toggle = document.querySelector<HTMLButtonElement>('#toc-toggle');
  const context = document.querySelector<HTMLElement>('#scroll-context');
  const navbar = document.querySelector<HTMLElement>('.navbar');
  if (!article || !panel || !sidebar || !toggle || !context) return;

  const builtOutline = panel.querySelector('[data-article-outline]');
  const list = builtOutline ?? createDevOutline(article);
  if (!builtOutline) panel.append(list);
  const links = new Map<HTMLElement, HTMLElement>();
  for (const link of list.querySelectorAll<HTMLAnchorElement>('li > a[href^="#"]')) {
    const heading = document.getElementById(decodeURIComponent(link.hash.slice(1)));
    if (heading && article.contains(heading) && link.parentElement) links.set(heading, link.parentElement);
  }
  const headings = [...links.keys()];
  const setOpen = (open: boolean) => {
    sidebar.classList.toggle('open', open);
    toggle.setAttribute('aria-expanded', String(open));
  };

  list.addEventListener('click', (event) => {
    if (event.target instanceof Element && event.target.closest('a[href^="#"]')) setOpen(false);
  });
  toggle.addEventListener('click', () => setOpen(!sidebar.classList.contains('open')));
  document.addEventListener('click', (event) => {
    if (!sidebar.contains(event.target as Node)) setOpen(false);
  });
  sidebar.addEventListener('keydown', (event) => {
    if (event.key === 'Escape' && sidebar.classList.contains('open')) {
      setOpen(false);
      toggle.focus();
    }
  });

  let visible: HTMLElement[] = [];
  const refreshHeadings = () => {
    visible = headings.filter((heading) => !heading.closest('details:not([open])') && heading.getClientRects().length > 0);
    const shown = new Set(visible);
    for (const [heading, item] of links) item.hidden = !shown.has(heading);
    sidebar.hidden = visible.length === 0;
    if (sidebar.hidden) setOpen(false);
  };
  let frame = 0;
  const updateContext = () => {
    frame = 0;
    const navBottom = navbar?.getBoundingClientRect().bottom ?? 90;
    const offset = navBottom + context.offsetHeight + 8;
    document.documentElement.style.setProperty('--heading-offset', `${offset}px`);
    context.style.top = `${navBottom}px`;
    const activeIndex = visible.findLastIndex((heading) => heading.getBoundingClientRect().top < offset + 1);
    if (activeIndex < 0) {
      context.textContent = '';
      context.classList.remove('visible');
      return;
    }
    const active = visible[activeIndex];
    const trail = [active.textContent?.trim()];
    let level = Number(active.tagName[1]);
    for (let index = activeIndex - 1; index >= 0 && level > 1; index--) {
      const heading = visible[index];
      const candidateLevel = Number(heading.tagName[1]);
      if (candidateLevel < level) {
        trail.unshift(heading.textContent?.trim());
        level = candidateLevel;
      }
    }
    context.textContent = trail.join('  ›  ');
    context.classList.add('visible');
  };
  const scheduleContext = () => {
    if (!frame) frame = requestAnimationFrame(updateContext);
  };
  const refreshOutline = () => {
    refreshHeadings();
    scheduleContext();
  };
  const followFragment = () => {
    if (!location.hash) return;
    let id: string;
    try {
      id = decodeURIComponent(location.hash.slice(1));
    } catch {
      return;
    }
    const target = document.getElementById(id);
    if (!target || !article.contains(target)) return;
    for (let parent = target.parentElement; parent && parent !== article; parent = parent.parentElement) {
      if (parent instanceof HTMLDetailsElement) parent.open = true;
    }
    refreshHeadings();
    updateContext();
    target.scrollIntoView();
  };
  article.addEventListener('toggle', refreshOutline, true);
  window.addEventListener('hashchange', followFragment);
  window.addEventListener('scroll', scheduleContext, { passive: true });
  window.addEventListener('resize', refreshOutline);
  new ResizeObserver(scheduleContext).observe(article);
  refreshOutline();
  followFragment();
}

function syncLessonProgress() {
  const cards = [...document.querySelectorAll('article > .tutorial-lesson, article .tutorial-row > .tutorial-lesson')];
  if (cards.length < 2) return;
  for (const [index, card] of cards.entries()) {
    const progress = card.querySelector('.tutorial-lesson__progress');
    if (!progress) continue;
    const dots = document.createElement('span');
    dots.className = 'tp-dots';
    for (const position of cards.keys()) {
      const dot = document.createElement('span');
      dot.className = position < index ? 'tp-dot tp-done' : position === index ? 'tp-dot tp-current' : 'tp-dot';
      dots.append(dot);
    }
    progress.replaceChildren(dots);
  }
}

wireCopyButtons();
wireCollapsibles();
wireOutline();
syncLessonProgress();
for (const player of document.querySelectorAll<HTMLAudioElement>('audio[data-initial-volume]')) {
  player.volume = Number(player.dataset.initialVolume);
}
