export function addCopyButton(pre: HTMLPreElement) {
  const code = pre.querySelector('code');
  if (!code || pre.closest('.bench')) return;
  const button = document.createElement('button');
  button.type = 'button';
  button.className = 'copy-btn';
  button.textContent = 'copy';
  button.addEventListener('click', async () => {
    try {
      await navigator.clipboard.writeText(code.textContent ?? '');
      button.textContent = 'copied';
    } catch {
      button.textContent = 'copy failed';
    }
    setTimeout(() => button.textContent = 'copy', 1500);
  });
  pre.style.position = 'relative';
  pre.append(button);
}
