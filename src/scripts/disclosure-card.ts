export function setCardOpen(card: HTMLElement, open: boolean) {
  const update = (target: HTMLElement, expanded: boolean) => {
    target.classList.toggle('open', expanded);
    target.querySelector('.collapsible-toggle')?.setAttribute('aria-expanded', String(expanded));
  };
  if (open) {
    const scope = card.closest('article') ?? document;
    for (const other of scope.querySelectorAll<HTMLElement>('maya-disclosure.open')) {
      if (other !== card) update(other, false);
    }
  }
  update(card, open);
}
